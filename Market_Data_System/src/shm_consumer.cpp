#include <chrono>
#include <thread>
#include <csignal>
#include <atomic>

#include <fmt/core.h>
#include <fmt/chrono.h>

#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shm_utils.hpp"

namespace {
    std::atomic<bool> g_running{true};
}

void signal_handler(int /*signal*/) {
    g_running = false;
}

int main() {
    // Setup signal handler for graceful shutdown
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("====================================\n");
    fmt::print("   SHM Consumer (Process B) Started\n");
    fmt::print("====================================\n\n");

    try {
        // Open shared memory
        mds::SharedMemory shm;
        mds::RingBuffer* ring_buffer = nullptr;

        fmt::print("[SHM] Waiting for shared memory...\n");
        
        // Retry loop to wait for publisher
        while (g_running && ring_buffer == nullptr) {
            try {
                ring_buffer = shm.open();
                fmt::print("[SHM] Connected to shared memory successfully\n\n");
            } catch (const std::exception&) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }

        if (!g_running) {
            fmt::print("[SHM Consumer] Interrupted while waiting for publisher\n");
            return 0;
        }

        uint64_t message_count = 0;
        uint64_t empty_polls = 0;
        auto start_time = std::chrono::steady_clock::now();

        fmt::print("[SHM Consumer] Starting to read market data...\n");
        fmt::print("Press Ctrl+C to stop\n\n");

        mds::MarketData data{};

        while (g_running) {
            if (ring_buffer->try_pop(data)) {
                // Calculate latency
                int64_t now_ns = mds::MarketData::now_ns();
                int64_t latency_ns = now_ns - data.timestamp_ns;

                message_count++;

                // Log every message with nanosecond precision
                if (message_count % 100 == 0 || message_count <= 10) {
                    fmt::print("[{}] {} | Bid: {:.2f} | Ask: {:.2f} | Latency: {} ns\n",
                        message_count,
                        data.instrument,
                        data.bid,
                        data.ask,
                        latency_ns);
                }

                // Print stats every 1000 messages
                if (message_count % 1000 == 0) {
                    auto now = std::chrono::steady_clock::now();
                    auto elapsed = std::chrono::duration<double>(now - start_time).count();
                    double rate = message_count / elapsed;
                    
                    fmt::print("\n[Stats] Messages: {} | Rate: {:.0f} msg/s | Buffer Size: {}\n\n",
                        message_count, rate, ring_buffer->size());
                }

                empty_polls = 0;
            } else {
                // Buffer empty, do a short spin-wait
                empty_polls++;
                if (empty_polls > 10000) {
                    // After many empty polls, sleep to reduce CPU usage
                    std::this_thread::sleep_for(std::chrono::microseconds(100));
                }
            }
        }

        fmt::print("\n[SHM Consumer] Shutting down...\n");
        fmt::print("[SHM Consumer] Total messages received: {}\n", message_count);
        fmt::print("[SHM Consumer] Goodbye!\n");

    } catch (const std::exception& e) {
        fmt::print("[ERROR] {}\n", e.what());
        return 1;
    }

    return 0;
}
