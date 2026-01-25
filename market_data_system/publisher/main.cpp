#include <boost/asio.hpp>
#include <fmt/core.h>
#include <fmt/chrono.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <memory>
#include <random>
#include <thread>
#include <vector>

#include "../common/message.hpp"
#include "../common/ring_buffer.hpp"
#include "../common/shared_memory.hpp"
#include "../common/fast_timestamp.hpp"
#include "../common/cpu_affinity.hpp"
#include "../common/socket_opts.hpp"

using boost::asio::ip::tcp;
using namespace market_data;

// Global flag for graceful shutdown
static std::atomic<bool> g_running{true};

void signal_handler(int) {
    g_running.store(false, std::memory_order_relaxed);
}

// TCP Session for each connected client
class TcpSession : public std::enable_shared_from_this<TcpSession> {
public:
    explicit TcpSession(tcp::socket socket)
        : socket_(std::move(socket)) {
        // Apply all low-latency socket optimizations
        optimize_socket_for_low_latency(socket_);
    }

    void send(const std::string& data) {
        auto self = shared_from_this();
        boost::asio::async_write(
            socket_,
            boost::asio::buffer(data + "\n"),
            [self](boost::system::error_code ec, std::size_t) {
                if (ec) {
                    // Connection closed or error - will be cleaned up
                }
            });
    }

    bool is_open() const { return socket_.is_open(); }

private:
    tcp::socket socket_;
};

// TCP Server to accept clients
class TcpServer {
public:
    TcpServer(boost::asio::io_context& io_ctx, uint16_t port)
        : acceptor_(io_ctx, tcp::endpoint(tcp::v4(), port)) {
        optimize_acceptor(acceptor_);
        fmt::print("[INFO] TCP Server listening on port {}\n", port);
        start_accept();
    }

    void broadcast(const std::string& data) {
        // Remove closed sessions and broadcast to active ones
        sessions_.erase(
            std::remove_if(sessions_.begin(), sessions_.end(),
                [](const auto& s) { return !s->is_open(); }),
            sessions_.end());

        for (auto& session : sessions_) {
            session->send(data);
        }
    }

    size_t client_count() const { return sessions_.size(); }

private:
    void start_accept() {
        acceptor_.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    fmt::print("[INFO] New TCP client connected\n");
                    sessions_.push_back(std::make_shared<TcpSession>(std::move(socket)));
                }
                start_accept();
            });
    }

    tcp::acceptor acceptor_;
    std::vector<std::shared_ptr<TcpSession>> sessions_;
};

// Market data generator with realistic prices
class MarketDataGenerator {
public:
    MarketDataGenerator() : rng_(std::random_device{}()) {
        // Initialize base prices for each instrument
        base_prices_ = {2850.0, 3500.0, 1450.0, 1650.0, 950.0,
                        580.0, 1200.0, 1800.0, 2400.0, 1350.0};
    }

    Message generate() {
        // Pick a random instrument
        static const char* instruments[] = {
            "RELIANCE", "TCS", "INFY", "HDFC", "ICICIBANK",
            "SBIN", "BHARTIARTL", "KOTAKBANK", "LT", "HCLTECH"
        };

        int idx = dist_instrument_(rng_);
        const char* instrument = instruments[idx];

        // Random walk the price (more realistic)
        double delta = dist_delta_(rng_);
        base_prices_[idx] += delta;

        // Keep prices in reasonable range
        if (base_prices_[idx] < 100.0) base_prices_[idx] = 100.0;
        if (base_prices_[idx] > 5000.0) base_prices_[idx] = 5000.0;

        double spread = dist_spread_(rng_);

        Message msg;
        std::strncpy(msg.instrument, instrument, sizeof(msg.instrument) - 1);
        msg.bid = base_prices_[idx];
        msg.ask = base_prices_[idx] + spread;
        msg.timestamp_ns = get_realtime_timestamp_ns();

        return msg;
    }

private:
    std::mt19937 rng_;
    std::vector<double> base_prices_;
    std::uniform_int_distribution<int> dist_instrument_{0, 9};
    std::uniform_real_distribution<double> dist_delta_{-2.0, 2.0};
    std::uniform_real_distribution<double> dist_spread_{0.05, 0.50};
};

int main(int argc, char* argv[]) {
    // Set up signal handling
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("╔══════════════════════════════════════════════════════════╗\n");
    fmt::print("║     Market Data Publisher (Process A)                    ║\n");
    fmt::print("╚══════════════════════════════════════════════════════════╝\n\n");

    // Parse command line args
    int cpu_core = 0;
    uint16_t port = 9000;
    int rate_us = 100;  // Microseconds between messages

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--cpu" && i + 1 < argc) {
            cpu_core = std::stoi(argv[++i]);
        } else if (arg == "--port" && i + 1 < argc) {
            port = static_cast<uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--rate" && i + 1 < argc) {
            rate_us = std::stoi(argv[++i]);
        } else if (arg == "--help") {
            fmt::print("Usage: {} [options]\n", argv[0]);
            fmt::print("  --cpu <n>    Pin to CPU core n (default: 0)\n");
            fmt::print("  --port <p>   TCP port (default: 9000)\n");
            fmt::print("  --rate <us>  Microseconds between messages (default: 100)\n");
            return 0;
        }
    }

    try {
        // Set CPU affinity for this thread
        fmt::print("[CONFIG] CPU cores available: {}\n", get_cpu_count());
        if (set_cpu_affinity(cpu_core)) {
            fmt::print("[CONFIG] Pinned to CPU core {}\n", cpu_core);
        } else {
            fmt::print("[WARN] Failed to set CPU affinity (may need root)\n");
        }

        // Try to set real-time priority
        if (set_realtime_priority()) {
            fmt::print("[CONFIG] Real-time priority enabled\n");
        } else {
            fmt::print("[WARN] Could not set real-time priority (may need root)\n");
        }

        // Initialize shared memory (as creator)
        SharedMemory shm(sizeof(RingBuffer), true);
        RingBuffer* ring_buffer = shm.get_as<RingBuffer>();
        ring_buffer->init();
        fmt::print("[INIT] Shared memory ring buffer initialized (capacity: {})\n",
                   RingBuffer::capacity());

        // Initialize TCP server
        boost::asio::io_context io_ctx;
        TcpServer tcp_server(io_ctx, port);

        // Run io_context in a separate thread (pinned to different core)
        std::thread io_thread([&io_ctx, cpu_core]() {
            // Pin IO thread to adjacent core
            set_cpu_affinity((cpu_core + 1) % get_cpu_count());
            io_ctx.run();
        });

        // Market data generator
        MarketDataGenerator generator;

        uint64_t msg_count = 0;
        uint64_t shm_success = 0;
        uint64_t shm_fail = 0;
        int64_t last_report_time = get_realtime_timestamp_ns();

        fmt::print("[RUN] Publishing market data at ~{} msg/sec (Ctrl+C to stop)\n\n",
                   1'000'000 / rate_us);

        while (g_running.load(std::memory_order_relaxed)) {
            // Generate market data
            Message msg = generator.generate();

            // Push to shared memory ring buffer
            if (LIKELY(ring_buffer->push(msg))) {
                ++shm_success;
            } else {
                ++shm_fail;  // Buffer full, consumer too slow
            }

            // Broadcast to TCP clients
            std::string json = msg.to_json();
            tcp_server.broadcast(json);

            ++msg_count;

            // Report stats every second
            int64_t now = get_realtime_timestamp_ns();
            if (now - last_report_time >= 1'000'000'000LL) {
                double rate = static_cast<double>(msg_count) /
                              ((now - last_report_time) / 1e9);
                fmt::print("{} msgs={} rate={:.0f}/s shm_ok={} shm_drop={} tcp_clients={}\n",
                           format_timestamp_fast(now),
                           msg_count, rate, shm_success, shm_fail,
                           tcp_server.client_count());
                last_report_time = now;
            }

            // Small delay to control rate
            if (rate_us > 0) {
                std::this_thread::sleep_for(std::chrono::microseconds(rate_us));
            }
        }

        fmt::print("\n[SHUTDOWN] Stopping...\n");
        fmt::print("[STATS] Total: {} | SHM success: {} | SHM dropped: {}\n",
                   msg_count, shm_success, shm_fail);

        io_ctx.stop();
        if (io_thread.joinable()) {
            io_thread.join();
        }

    } catch (const std::exception& e) {
        fmt::print(stderr, "[ERROR] {}\n", e.what());
        return 1;
    }

    return 0;
}
