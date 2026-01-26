#include "tcp_consumer.h"
#include "../common/hft_clock.h"
#include "../common/tcp_optimizer.h"
#include "../common/cpu_affinity.h"

#include <thread>
#include <fmt/format.h>

TCPConsumer::TCPConsumer() : socket_(io_context_) {}

TCPConsumer::~TCPConsumer() {
    stop();
}

void TCPConsumer::connect_to_publisher() {
    tcp::resolver resolver(io_context_);
    auto endpoints = resolver.resolve(config::TCP_HOST,
                                      std::to_string(config::TCP_PORT));

    boost::asio::connect(socket_, endpoints);

    // Apply TCP optimizations
    TCPOptimizer::optimize_socket(socket_.native_handle());

    fmt::print("[TCP] Connected to publisher at {}:{}\n",
              config::TCP_HOST, config::TCP_PORT);
}

void TCPConsumer::read_loop() {
    boost::asio::async_read_until(
        socket_, read_buffer_, '\n',
        [this](boost::system::error_code ec, std::size_t /*bytes_transferred*/) {
            if (!ec) {
                // Extract line from buffer
                std::istream is(&read_buffer_);
                std::string line;
                std::getline(is, line);

                // Handle the message
                handle_message(line);

                // Continue reading if still running
                if (running_.load(std::memory_order_acquire)) {
                    read_loop();
                }
            } else {
                if (running_.load(std::memory_order_acquire)) {
                    fmt::print(stderr, "[TCP] Read error: {}\n", ec.message());
                }
                running_.store(false, std::memory_order_release);
            }
        }
    );
}

void TCPConsumer::handle_message(const std::string& json_line) {
    try {
        // Parse JSON
        MarketData data = MarketData::from_json(json_line);

        // Calculate latency
        uint64_t now_ns = HFTClock::get_timestamp_ns();
        uint64_t latency_ns = now_ns - data.timestamp_ns;
        double latency_us = latency_ns / 1000.0;

        // Accumulate statistics
        total_latency_us_ += latency_ns / 1000;

        // Log received data with fmt (NO std::cout)
        fmt::print("[TCP] {} BID={:.2f} ASK={:.2f} LATENCY={:.2f}us\n",
                  data.instrument, data.bid, data.ask, latency_us);

        message_count_.fetch_add(1, std::memory_order_relaxed);

        // Print statistics every 100 messages
        uint64_t count = message_count_.load(std::memory_order_relaxed);
        if (count % 100 == 0) {
            double avg_latency = static_cast<double>(total_latency_us_) / count;
            fmt::print("[STATS] Messages: {}, Avg Latency: {:.2f}us\n",
                      count, avg_latency);
        }
    } catch (const std::exception& e) {
        fmt::print(stderr, "[TCP] Failed to parse message: {}\n", e.what());
    }
}

void TCPConsumer::start() {
    if (running_.exchange(true)) {
        return;  // Already running
    }

    fmt::print("[TCP CONSUMER] Starting...\n");

    // Pin to CPU core
    CPUAffinityManager::pin_to_core(config::TCP_CONSUMER_CORE);
    CPUAffinityManager::set_realtime_priority(config::RT_PRIORITY_TCP_CONSUMER);

    // Connect to publisher
    connect_to_publisher();

    // Start async read loop
    read_loop();

    fmt::print("[TCP CONSUMER] Starting event loop\n");
    fmt::print("[TCP CONSUMER] Format: [TCP] INSTRUMENT BID=x.xx ASK=x.xx LATENCY=x.xxus\n");
    fmt::print("-------------------------------------------------------------------\n");

    // Run io_context (blocks until stopped)
    io_context_.run();

    uint64_t count = message_count_.load();
    if (count > 0) {
        double avg_latency = static_cast<double>(total_latency_us_) / count;
        fmt::print("\n[STATS] Final - Messages: {}, Avg Latency: {:.2f}us\n",
                  count, avg_latency);
    }

    fmt::print("[TCP CONSUMER] Event loop stopped\n");
}

void TCPConsumer::stop() {
    if (!running_.exchange(false)) {
        return;  // Already stopped
    }

    fmt::print("[TCP CONSUMER] Stopping...\n");

    // Close socket
    if (socket_.is_open()) {
        socket_.close();
    }

    // Stop io_context
    io_context_.stop();

    fmt::print("[TCP CONSUMER] Total messages received: {}\n",
              message_count_.load());
}
