#include <chrono>
#include <thread>
#include <csignal>
#include <atomic>

#include <boost/asio.hpp>
#include <fmt/core.h>
#include <fmt/chrono.h>

#include "market_data.hpp"
#include "tcp_client.hpp"

namespace {
    std::atomic<bool> g_running{true};
    std::atomic<uint64_t> g_message_count{0};
}

void signal_handler(int /*signal*/) {
    g_running = false;
}

int main() {
    // Setup signal handler for graceful shutdown
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("====================================\n");
    fmt::print("   TCP Consumer (Process C) Started\n");
    fmt::print("====================================\n\n");

    try {
        boost::asio::io_context io_context;

        auto start_time = std::chrono::steady_clock::now();

        // Message handler callback
        auto handler = [&start_time](const mds::MarketData& data) {
            // Calculate latency
            int64_t now_ns = mds::MarketData::now_ns();
            int64_t latency_ns = now_ns - data.timestamp_ns;

            uint64_t count = ++g_message_count;

            // Log every message with nanosecond precision
            if (count % 100 == 0 || count <= 10) {
                fmt::print("[{}] {} | Bid: {:.2f} | Ask: {:.2f} | Latency: {} ns\n",
                    count,
                    data.instrument,
                    data.bid,
                    data.ask,
                    latency_ns);
            }

            // Print stats every 1000 messages
            if (count % 1000 == 0) {
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration<double>(now - start_time).count();
                double rate = count / elapsed;
                
                fmt::print("\n[Stats] Messages: {} | Rate: {:.0f} msg/s\n\n",
                    count, rate);
            }
        };

        fmt::print("[TCP Consumer] Connecting to localhost:9000...\n");
        
        mds::TcpClient client(io_context, "127.0.0.1", 9000, handler);

        fmt::print("[TCP Consumer] Starting to receive market data...\n");
        fmt::print("Press Ctrl+C to stop\n\n");

        // Run io_context in a separate thread
        std::thread io_thread([&io_context]() {
            io_context.run();
        });

        // Wait for shutdown signal
        while (g_running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        fmt::print("\n[TCP Consumer] Shutting down...\n");
        
        // Stop io_context
        client.close();
        io_context.stop();
        if (io_thread.joinable()) {
            io_thread.join();
        }

        fmt::print("[TCP Consumer] Total messages received: {}\n", g_message_count.load());
        fmt::print("[TCP Consumer] Goodbye!\n");

    } catch (const std::exception& e) {
        fmt::print("[ERROR] {}\n", e.what());
        return 1;
    }

    return 0;
}
