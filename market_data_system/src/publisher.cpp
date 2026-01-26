// Process A - Market Data Publisher
#include "market_data.h"
#include "ring_buffer.h"
#include "fast_clock.h"
#include "cpu_affinity.h"
#include <fmt/core.h>

#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <fcntl.h>
#include <unistd.h>
#include <csignal>
#include <cstring>
#include <cstdlib>

volatile sig_atomic_t running = 1;
void signal_handler(int) { running = 0; }

FastClock fast_clock;

int main() {
    pin_to_cpu(0);

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Setup shared memory
    shm_unlink(SHM_NAME);
    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd == -1) {
        fmt::print("Error: shm_open failed\n");
        return 1;
    }
    ftruncate(shm_fd, sizeof(RingBuffer));

    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) {
        fmt::print("Error: mmap failed\n");
        return 1;
    }
    RingBuffer* ring = new (ptr) RingBuffer();

    // Setup TCP server
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setsockopt(server_fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(TCP_PORT);

    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        fmt::print("Error: bind failed\n");
        return 1;
    }
    listen(server_fd, 5);
    fcntl(server_fd, F_SETFL, O_NONBLOCK);

    fmt::print("Publisher started - TCP: {}, SHM: {}\n", TCP_PORT, SHM_NAME);

    // Simple array for clients (max 10)
    int clients[10];
    int num_clients = 0;

    char json[256];
    unsigned long msg_count = 0;

    srand(42);

    while (running) {
        // Accept new client
        int client = accept(server_fd, nullptr, nullptr);
        if (client > 0 && num_clients < 10) {
            setsockopt(client, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
            clients[num_clients] = client;
            num_clients++;
            fmt::print("Client connected (total: {})\n", num_clients);
        }

        // Generate market data
        MarketData msg;
        strcpy(msg.instrument, "RELIANCE");
        msg.bid = 2800.0 + (rand() % 10000) / 100.0;
        msg.ask = msg.bid + 0.25 + (rand() % 75) / 100.0;
        msg.timestamp_ns = fast_clock.now_ns();

        // Push to shared memory
        ring->push(msg);

        // Create JSON
        int len = snprintf(json, sizeof(json),
            "{\"instrument\":\"%s\",\"bid\":%.2f,\"ask\":%.2f,\"timestamp_ns\":%lld}\n",
            msg.instrument, msg.bid, msg.ask, (long long)msg.timestamp_ns);

        // Send to all clients
        for (int i = 0; i < num_clients; i++) {
            if (send(clients[i], json, len, MSG_NOSIGNAL) <= 0) {
                close(clients[i]);
                for (int j = i; j < num_clients - 1; j++) {
                    clients[j] = clients[j + 1];
                }
                num_clients--;
                i--;
            }
        }

        msg_count++;
        if (msg_count % 10000 == 0) {
            fmt::print("Published {} messages\n", msg_count);
        }

        usleep(100);
    }

    // Cleanup
    fmt::print("\nTotal published: {}\n", msg_count);
    for (int i = 0; i < num_clients; i++) {
        close(clients[i]);
    }
    close(server_fd);
    munmap(ptr, sizeof(RingBuffer));
    shm_unlink(SHM_NAME);

    return 0;
}
