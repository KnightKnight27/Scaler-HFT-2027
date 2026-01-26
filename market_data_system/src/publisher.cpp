// Process A - Market Data Publisher
// Generates market data, sends via TCP and Shared Memory

#include <fmt/core.h>
#ifdef __linux__
#include <sched.h>
#endif
#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <random>
#include <thread>

#include "market_data.h"
#include "ring_buffer.h"

// Global ring buffer pointer (shared memory)
RingBuffer* g_ring_buffer = nullptr;

// Setup shared memory
RingBuffer* setup_shared_memory() {
    // Remove old shm if exists
    shm_unlink(SHM_NAME);

    // Create shared memory object
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (fd == -1) {
        fmt::print("Error: shm_open failed\n");
        return nullptr;
    }

    // Set size
    if (ftruncate(fd, sizeof(RingBuffer)) == -1) {
        fmt::print("Error: ftruncate failed\n");
        close(fd);
        return nullptr;
    }

    // Map to memory
    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (ptr == MAP_FAILED) {
        fmt::print("Error: mmap failed\n");
        return nullptr;
    }

    // Initialize ring buffer
    RingBuffer* rb = new (ptr) RingBuffer();
    fmt::print("[Publisher] Shared memory created: {}\n", SHM_NAME);
    return rb;
}

// Setup TCP server
int setup_tcp_server() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        fmt::print("Error: socket creation failed\n");
        return -1;
    }

    // Reuse address
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Disable Nagle's algorithm for low latency
    setsockopt(server_fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    // Bind
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(TCP_HOST);
    addr.sin_port = htons(TCP_PORT);

    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) == -1) {
        fmt::print("Error: bind failed\n");
        close(server_fd);
        return -1;
    }

    // Listen
    if (listen(server_fd, 1) == -1) {
        fmt::print("Error: listen failed\n");
        close(server_fd);
        return -1;
    }

    fmt::print("[Publisher] TCP server listening on {}:{}\n", TCP_HOST, TCP_PORT);
    return server_fd;
}

// Generate dummy market data
MarketData generate_market_data() {
    static std::mt19937 rng(42);
    static std::uniform_real_distribution<double> price_dist(2800.0, 2900.0);
    static std::uniform_real_distribution<double> spread_dist(0.25, 1.0);
    static const char* instruments[] = {"CE", "PE", "FUT", "NIFTY", "BANKNIFTY"};
    static std::uniform_int_distribution<int> inst_dist(0, 4);

    MarketData data{};
    data.set_instrument(instruments[inst_dist(rng)]);
    data.bid = price_dist(rng);
    data.ask = data.bid + spread_dist(rng);
    data.timestamp_ns = get_timestamp_ns();

    return data;
}

// Convert MarketData to JSON string
std::string to_json(const MarketData& data) {
    return fmt::format(R"({{"instrument":"{}","bid":{:.2f},"ask":{:.2f},"timestamp_ns":{}}})",
                       data.instrument, data.bid, data.ask, data.timestamp_ns);
}

// Pin thread to specific CPU core (Linux only)
void set_cpu_affinity(int cpu_id) {
#ifdef __linux__
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);
    if (sched_setaffinity(0, sizeof(cpuset), &cpuset) == 0) {
        fmt::print("[Publisher] Pinned to CPU {}\n", cpu_id);
    }
#endif
}

int main() {
    fmt::print("=== Market Data Publisher (Process A) ===\n");

    set_cpu_affinity(0);  // Pin to CPU 0

    // Setup shared memory
    g_ring_buffer = setup_shared_memory();
    if (!g_ring_buffer) {
        return 1;
    }

    // Setup TCP server
    int server_fd = setup_tcp_server();
    if (server_fd == -1) {
        return 1;
    }

    fmt::print("[Publisher] Waiting for TCP consumer to connect...\n");

    // Accept TCP connection
    sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);
    int client_fd = accept(server_fd, (sockaddr*)&client_addr, &client_len);

    if (client_fd == -1) {
        fmt::print("Error: accept failed\n");
        close(server_fd);
        return 1;
    }

    // Disable Nagle on client socket too
    int opt = 1;
    setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    fmt::print("[Publisher] TCP consumer connected!\n");
    fmt::print("[Publisher] Starting to publish market data...\n\n");

    // Main publishing loop
    int msg_count = 0;
    while (msg_count < 100) {  // Send 100 messages for demo
        MarketData data = generate_market_data();
        std::string json = to_json(data);

        // Send via TCP
        std::string tcp_msg = json + "\n";
        ssize_t sent = send(client_fd, tcp_msg.c_str(), tcp_msg.size(), 0);
        if (sent <= 0) {
            fmt::print("[Publisher] TCP send failed, client disconnected?\n");
            break;
        }

        // Push to shared memory
        if (!g_ring_buffer->push(data)) {
            fmt::print("[Publisher] Ring buffer full, dropping message\n");
        }

        fmt::print("[Publisher] Sent #{}: {}\n", ++msg_count, json);

        // Small delay (in real HFT this would be market-driven)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    fmt::print("\n[Publisher] Done! Sent {} messages\n", msg_count);

    // Cleanup
    close(client_fd);
    close(server_fd);
    munmap(g_ring_buffer, sizeof(RingBuffer));
    shm_unlink(SHM_NAME);

    return 0;
}
