#include "common.h"
#include "ring_buffer.h"
#include <fmt/core.h>

#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <fcntl.h>
#include <unistd.h>
#include <csignal>
#include <cstring>
#include <ctime>
#include <random>
#include <thread>
#include <vector>

volatile sig_atomic_t g_running = 1;
void signal_handler(int) { g_running = 0; }

inline int64_t get_timestamp_ns() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1'000'000'000LL + ts.tv_nsec;
}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // Setup shared memory
    shm_unlink(SHM_NAME);
    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd == -1) { perror("shm_open"); return 1; }
    if (ftruncate(shm_fd, sizeof(RingBuffer)) == -1) { perror("ftruncate"); return 1; }
    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) { perror("mmap"); return 1; }
    auto* ring = new (ptr) RingBuffer();

    // Setup TCP server
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setsockopt(server_fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(TCP_PORT);
    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(server_fd, 5) < 0) { perror("listen"); return 1; }
    fcntl(server_fd, F_SETFL, O_NONBLOCK);

    fmt::print("Publisher started. SHM: {} TCP: {}\n", SHM_NAME, TCP_PORT);

    std::vector<int> clients;
    std::mt19937 rng(42);
    std::uniform_real_distribution<double> price(2800.0, 2900.0);
    std::uniform_real_distribution<double> spread(0.25, 1.0);
    char json[256];
    uint64_t msg_count = 0;

    while (g_running) {
        // Accept new clients
        int client = accept(server_fd, nullptr, nullptr);
        if (client > 0) {
            setsockopt(client, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
            clients.push_back(client);
            fmt::print("Client connected (total: {})\n", clients.size());
        }

        // Generate market data
        MarketData msg{};
        std::memcpy(msg.instrument, "RELIANCE", 8);
        msg.bid = price(rng);
        msg.ask = msg.bid + spread(rng);
        msg.timestamp_ns = get_timestamp_ns();

        // Push to SHM
        ring->push(msg);

        // Send JSON to TCP clients
        int len = snprintf(json, sizeof(json),
            R"({"instrument":"%s","bid":%.2f,"ask":%.2f,"timestamp_ns":%lld})""\n",
            msg.instrument, msg.bid, msg.ask, (long long)msg.timestamp_ns);

        for (auto it = clients.begin(); it != clients.end();) {
            if (send(*it, json, len, MSG_NOSIGNAL) <= 0) {
                close(*it);
                it = clients.erase(it);
            } else {
                ++it;
            }
        }

        ++msg_count;
        if (msg_count % 10000 == 0) {
            fmt::print("Published {} messages\n", msg_count);
        }

        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }

    for (int c : clients) close(c);
    close(server_fd);
    munmap(ptr, sizeof(RingBuffer));
    shm_unlink(SHM_NAME);
    fmt::print("Publisher stopped. Total: {} messages\n", msg_count);
    return 0;
}
