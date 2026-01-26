#include "shm_consumer.h"
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>
#include <fmt/format.h>

std::atomic<bool> g_shutdown_requested{false};

void signal_handler(int signum) {
    fmt::print("\n[INFO] Shutdown signal received ({})\n", signum);
    g_shutdown_requested.store(true, std::memory_order_release);
}

int main() {
    // Setup signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    fmt::print("===========================================\n");
    fmt::print("Shared Memory Consumer (Process B)\n");
    fmt::print("===========================================\n");

    try {
        SHMConsumer consumer;

        // Start in separate thread so we can handle signals
        std::thread consumer_thread([&consumer]() {
            consumer.start();
        });

        // Wait for shutdown signal
        while (!g_shutdown_requested.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // Stop consumer
        consumer.stop();

        // Wait for consumer thread
        consumer_thread.join();

        fmt::print("[INFO] SHM Consumer shutdown complete\n");
        return 0;

    } catch (const std::exception& e) {
        fmt::print(stderr, "[ERROR] Exception: {}\n", e.what());
        return 1;
    }
}
