#include "common.hpp"
#include "ring_buffer.hpp"

#include <fmt/core.h>
#include <fmt/format.h>

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>

#include <chrono>
#include <thread>
#include <cstring>
#include <random>
#include <iostream>
#include <csignal>

// Global flag for clean shutdown
volatile std::sig_atomic_t g_running = 1;

void signal_handler(int) {
    g_running = 0;
}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // 1. Setup Shared Memory
    // ---------------------------------------------------------
    // Unlink properly on start to ensure clean state (optional, but good for dev)
    shm_unlink(SHM_NAME);

    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (ftruncate(shm_fd, sizeof(SPSC_RingBuffer)) == -1) {
        perror("ftruncate");
        return 1;
    }

    void* ptr = mmap(0, sizeof(SPSC_RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    // initialize ring buffer via placement new
    SPSC_RingBuffer* ring_buffer = new (ptr) SPSC_RingBuffer();


    // 2. Setup TCP Server
    // ---------------------------------------------------------
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt");
        return 1;
    }
    
    // Performance: TCP_NODELAY (Disable Nagle)
    if (setsockopt(server_fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt))) {
        perror("setsockopt TCP_NODELAY");
        return 1;
    }

    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY; // Bind to all interfaces (or use 127.0.0.1 explicitly)
    address.sin_port = htons(TCP_PORT);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("bind");
        return 1;
    }

    if (listen(server_fd, 1) < 0) {
        perror("listen");
        return 1;
    }

    fmt::print("Publisher started. Waiting for TCP consumer connection...\n");

    // Blocking accept for simplicity of this demo (wait for consumer C)
    int client_socket = accept(server_fd, nullptr, nullptr);
    if (client_socket < 0) {
        perror("accept");
        return 1;
    }
    fmt::print("TCP Consumer connected.\n");


    // 3. Market Data Generation & Loop
    // ---------------------------------------------------------
    std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<double> price_dist(2800.0, 2900.0);
    
    double current_bid = 2850.0;
    
    fmt::print("Starting data publication...\n");

    while (g_running) {
        // Update price (random walk)
        double change = (price_dist(rng) - 2850.0) * 0.01;
        current_bid += change;
        double current_ask = current_bid + 0.50;

        MarketDataMessage msg;
        std::strncpy(msg.instrument, "RELIANCE", sizeof(msg.instrument));
        msg.bid = current_bid;
        msg.ask = current_ask;
        
        using namespace std::chrono;
        msg.timestamp_ns = duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count();


        // A) Publish to Shared Memory
        // ---------------------------
        if (!ring_buffer->push(msg)) {
             // Ring buffer full, we can drop or yield. 
             // For reliable feed, we might spin, but for low-latency drop is sometimes better than stalling publisher.
             // We'll just yield briefly.
             std::this_thread::yield(); 
        }

        // B) Publish to TCP
        // -----------------
        // Serialize to JSON
        std::string json_msg = fmt::format(
            "{{\"instrument\":\"{}\",\"bid\":{:.2f},\"ask\":{:.2f},\"timestamp_ns\":{}}}\n",
            msg.instrument, msg.bid, msg.ask, msg.timestamp_ns
        );

        // Send non-blocking or blocking? We can just send.
        ssize_t sent = send(client_socket, json_msg.c_str(), json_msg.size(), 0); 
        if (sent == -1) {
            // EPIPE or connection lost
            // For simple demo, we might break or try to reconnect? 
            // We'll just log and break.
            fmt::print("Client disconnected.\n");
            break;
        }

        // Rate limit (e.g., 100k updates/sec => 10 us sleep)
        std::this_thread::sleep_for(std::chrono::microseconds(10));
    }

    // Cleanup
    close(client_socket);
    close(server_fd);
    
    // We don't munmap the ring buffer pointer since we placed it with placement new (trivially destructible),
    // but we should clean up shared memory resources if we are the owner.
    munmap(ptr, sizeof(SPSC_RingBuffer));
    shm_unlink(SHM_NAME); // Clean up SHM file

    fmt::print("Publisher stopped.\n");
    return 0;
}
