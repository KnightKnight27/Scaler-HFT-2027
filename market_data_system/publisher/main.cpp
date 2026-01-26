#include "publisher.h"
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
    fmt::print("Market Data Publisher (Process A)\n");
    fmt::print("===========================================\n");

    try {
        Publisher publisher;

        // Start in separate thread so we can handle signals
        std::thread pub_thread([&publisher]() {
            publisher.start();
        });

        // Wait for shutdown signal
        while (!g_shutdown_requested.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // Stop publisher
        publisher.stop();

        // Wait for publisher thread
        pub_thread.join();

        fmt::print("[INFO] Publisher shutdown complete\n");
        return 0;

    } catch (const std::exception& e) {
        fmt::print(stderr, "[ERROR] Exception: {}\n", e.what());
        return 1;
    }
}
