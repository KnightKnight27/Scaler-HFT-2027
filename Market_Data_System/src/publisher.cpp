#include <chrono>
#include <thread>
#include <random>
#include <csignal>
#include <atomic>

#include <boost/asio.hpp>
#include <fmt/core.h>
#include <fmt/chrono.h>

#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shm_utils.hpp"
#include "tcp_server.hpp"

namespace {
    std::atomic<bool> g_running{true};
}

void signal_handler(int /*signal*/) {
    g_running = false;
}

// Generate dummy market data
mds::MarketData generate_market_data(std::mt19937& rng) {
    static const char* instruments[] = {
        "RELIANCE", "TCS", "INFY", "HDFC", "ICICIBANK",
        "SBIN", "BAJFINANCE", "HCLTECH", "WIPRO", "AXISBANK"
    };
    
    std::uniform_int_distribution<> idx_dist(0, 9);
    std::uniform_real_distribution<> price_dist(1000.0, 5000.0);
    std::uniform_real_distribution<> spread_dist(0.25, 1.0);
    
    mds::MarketData data{};
    data.set_instrument(instruments[idx_dist(rng)]);
    data.bid = price_dist(rng);
    data.ask = data.bid + spread_dist(rng);
    data.timestamp_ns = mds::MarketData::now_ns();
    
    return data;
}

int main() {
    // Setup signal handler for graceful shutdown
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("====================================\n");
    fmt::print("   Market Data Publisher Started\n");
    fmt::print("====================================\n\n");

    try {
        // Create shared memory
        mds::SharedMemory shm;
        mds::RingBuffer* ring_buffer = shm.create();
        fmt::print("[SHM] Shared memory created successfully\n");

        // Create TCP server
        boost::asio::io_context io_context;
        mds::TcpServer tcp_server(io_context, 9000);
        fmt::print("[TCP] Server listening on port 9000\n\n");

        // Run io_context in a separate thread
        std::thread io_thread([&io_context]() {
            boost::asio::executor_work_guard<boost::asio::io_context::executor_type> 
                work_guard = boost::asio::make_work_guard(io_context);
            io_context.run();
        });

        // Random number generator
        std::random_device rd;
        std::mt19937 rng(rd());

        uint64_t message_count = 0;
        auto start_time = std::chrono::steady_clock::now();

        fmt::print("[Publisher] Starting market data generation...\n");
        fmt::print("Press Ctrl+C to stop\n\n");

        while (g_running) {
            // Generate market data
            mds::MarketData data = generate_market_data(rng);

            // Write to shared memory ring buffer
            if (!ring_buffer->try_push(data)) {
                // Buffer full, consumer not keeping up
                fmt::print("[WARN] Ring buffer full, dropping message\n");
            }

            // Broadcast via TCP
            tcp_server.broadcast(data);

            message_count++;

            // Log every 1000 messages
            if (message_count % 1000 == 0) {
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration<double>(now - start_time).count();
                double rate = message_count / elapsed;
                
                fmt::print("[Stats] Messages: {} | Rate: {:.0f} msg/s | TCP Clients: {}\n",
                    message_count, rate, tcp_server.client_count());
            }

            // Simulate ~1000 messages per second
            std::this_thread::sleep_for(std::chrono::microseconds(1000));
        }

        fmt::print("\n[Publisher] Shutting down...\n");
        
        // Stop io_context
        io_context.stop();
        if (io_thread.joinable()) {
            io_thread.join();
        }

        fmt::print("[Publisher] Total messages published: {}\n", message_count);
        fmt::print("[Publisher] Goodbye!\n");

    } catch (const std::exception& e) {
        fmt::print("[ERROR] {}\n", e.what());
        return 1;
    }

    return 0;
}
