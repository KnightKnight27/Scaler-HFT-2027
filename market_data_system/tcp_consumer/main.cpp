#include <boost/asio.hpp>
#include <fmt/core.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstring>
#include <string>
#include <thread>
#include <algorithm>
#include <vector>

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

// Latency statistics tracker
class LatencyStats {
public:
    void record(int64_t latency_ns) {
        latencies_.push_back(latency_ns);
        total_latency_ += latency_ns;
        ++count_;

        if (latency_ns < min_latency_) min_latency_ = latency_ns;
        if (latency_ns > max_latency_) max_latency_ = latency_ns;
    }

    void print_summary() const {
        if (count_ == 0) return;

        double avg = static_cast<double>(total_latency_) / count_;

        std::vector<int64_t> sorted = latencies_;
        std::sort(sorted.begin(), sorted.end());

        int64_t p50 = sorted[sorted.size() * 50 / 100];
        int64_t p95 = sorted[sorted.size() * 95 / 100];
        int64_t p99 = sorted[sorted.size() * 99 / 100];

        fmt::print("\n╔══════════════════════════════════════════════════════════╗\n");
        fmt::print("║                  LATENCY STATISTICS                      ║\n");
        fmt::print("╠══════════════════════════════════════════════════════════╣\n");
        fmt::print("║  Count:     {:>12}                                 ║\n", count_);
        fmt::print("║  Min:       {:>12} ns                              ║\n", min_latency_);
        fmt::print("║  Max:       {:>12} ns                              ║\n", max_latency_);
        fmt::print("║  Avg:       {:>12.0f} ns                              ║\n", avg);
        fmt::print("║  P50:       {:>12} ns                              ║\n", p50);
        fmt::print("║  P95:       {:>12} ns                              ║\n", p95);
        fmt::print("║  P99:       {:>12} ns                              ║\n", p99);
        fmt::print("╚══════════════════════════════════════════════════════════╝\n");
    }

private:
    std::vector<int64_t> latencies_;
    int64_t total_latency_ = 0;
    uint64_t count_ = 0;
    int64_t min_latency_ = INT64_MAX;
    int64_t max_latency_ = 0;
};

// Simple JSON parser for our specific format
struct ParsedMessage {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;

    bool parse(const std::string& json) {
        auto find_string = [&](const char* key) -> std::string {
            std::string search = std::string("\"") + key + "\":\"";
            auto pos = json.find(search);
            if (pos == std::string::npos) return "";
            pos += search.length();
            auto end = json.find("\"", pos);
            if (end == std::string::npos) return "";
            return json.substr(pos, end - pos);
        };

        auto find_number = [&](const char* key) -> double {
            std::string search = std::string("\"") + key + "\":";
            auto pos = json.find(search);
            if (pos == std::string::npos) return 0.0;
            pos += search.length();
            return std::stod(json.substr(pos));
        };

        auto find_long = [&](const char* key) -> int64_t {
            std::string search = std::string("\"") + key + "\":";
            auto pos = json.find(search);
            if (pos == std::string::npos) return 0;
            pos += search.length();
            return std::stoll(json.substr(pos));
        };

        std::string inst = find_string("instrument");
        if (inst.empty()) return false;

        std::strncpy(instrument, inst.c_str(), sizeof(instrument) - 1);
        instrument[sizeof(instrument) - 1] = '\0';
        bid = find_number("bid");
        ask = find_number("ask");
        timestamp_ns = find_long("timestamp_ns");

        return true;
    }
};

class TcpClient {
public:
    TcpClient(boost::asio::io_context& io_ctx, const std::string& host, uint16_t port,
              bool verbose, LatencyStats& stats)
        : socket_(io_ctx), host_(host), port_(port), verbose_(verbose), stats_(stats) {
    }

    bool connect() {
        try {
            tcp::resolver resolver(socket_.get_executor());
            auto endpoints = resolver.resolve(host_, std::to_string(port_));
            boost::asio::connect(socket_, endpoints);

            // Apply all low-latency optimizations
            optimize_socket_for_low_latency(socket_);

            fmt::print("[CONN] Connected to {}:{}\n", host_, port_);
            return true;
        } catch (const std::exception& e) {
            fmt::print(stderr, "[ERROR] Connection failed: {}\n", e.what());
            return false;
        }
    }

    void start_reading() {
        read_line();
    }

    uint64_t message_count() const { return msg_count_; }

private:
    void read_line() {
        boost::asio::async_read_until(
            socket_,
            buffer_,
            '\n',
            [this](boost::system::error_code ec, std::size_t) {
                if (!ec) {
                    std::istream is(&buffer_);
                    std::string line;
                    std::getline(is, line);

                    if (!line.empty() && line.back() == '\r') {
                        line.pop_back();
                    }

                    process_message(line);

                    if (g_running.load(std::memory_order_relaxed)) {
                        read_line();
                    }
                } else if (ec != boost::asio::error::operation_aborted) {
                    fmt::print(stderr, "[ERROR] Read error: {}\n", ec.message());
                }
            });
    }

    void process_message(const std::string& json) {
        ParsedMessage msg;
        if (msg.parse(json)) {
            int64_t receive_time = get_realtime_timestamp_ns();
            int64_t latency_ns = receive_time - msg.timestamp_ns;
            stats_.record(latency_ns);

            if (verbose_) {
                fmt::print("{} {} BID={:.2f} ASK={:.2f} [lat: {} ns]\n",
                           format_timestamp_fast(msg.timestamp_ns),
                           msg.instrument,
                           msg.bid,
                           msg.ask,
                           latency_ns);
            }

            ++msg_count_;

            // Report stats every 10000 messages (less frequent than SHM)
            if (msg_count_ % 10000 == 0 && !verbose_) {
                int64_t now = get_realtime_timestamp_ns();
                fmt::print("{} [TCP] msgs={}\n",
                           format_timestamp_fast(now), msg_count_);
            }
        }
    }

    tcp::socket socket_;
    std::string host_;
    uint16_t port_;
    bool verbose_;
    LatencyStats& stats_;
    boost::asio::streambuf buffer_;
    uint64_t msg_count_ = 0;
};

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("╔══════════════════════════════════════════════════════════╗\n");
    fmt::print("║     Market Data Consumer - TCP (Process C)               ║\n");
    fmt::print("╚══════════════════════════════════════════════════════════╝\n\n");

    // Parse command line args
    std::string host = "127.0.0.1";
    uint16_t port = 9000;
    int cpu_core = 3;  // Default to core 3 (different from others)
    bool verbose = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            port = static_cast<uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--cpu" && i + 1 < argc) {
            cpu_core = std::stoi(argv[++i]);
        } else if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        } else if (arg == "--help") {
            fmt::print("Usage: {} [options]\n", argv[0]);
            fmt::print("  --host <h>    Server host (default: 127.0.0.1)\n");
            fmt::print("  --port <p>    Server port (default: 9000)\n");
            fmt::print("  --cpu <n>     Pin to CPU core n (default: 3)\n");
            fmt::print("  -v, --verbose Print every message\n");
            return 0;
        }
    }

    try {
        // Set CPU affinity
        fmt::print("[CONFIG] CPU cores available: {}\n", get_cpu_count());
        if (set_cpu_affinity(cpu_core)) {
            fmt::print("[CONFIG] Pinned to CPU core {}\n", cpu_core);
        } else {
            fmt::print("[WARN] Failed to set CPU affinity\n");
        }

        // Try to set real-time priority
        if (set_realtime_priority()) {
            fmt::print("[CONFIG] Real-time priority enabled\n");
        } else {
            fmt::print("[WARN] Could not set real-time priority\n");
        }

        boost::asio::io_context io_ctx;
        LatencyStats stats;

        TcpClient client(io_ctx, host, port, verbose, stats);

        // Retry connection until successful or shutdown
        fmt::print("[INIT] Connecting to {}:{}...\n", host, port);
        while (g_running.load(std::memory_order_relaxed) && !client.connect()) {
            fmt::print("[WAIT] Retrying in 1 second...\n");
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        if (!g_running.load(std::memory_order_relaxed)) {
            fmt::print("[EXIT] Shutdown before connecting\n");
            return 0;
        }

        fmt::print("[RUN] Consuming market data... (Ctrl+C to stop)\n\n");

        client.start_reading();

        auto work_guard = boost::asio::make_work_guard(io_ctx);

        std::thread io_thread([&io_ctx]() {
            io_ctx.run();
        });

        // Wait for shutdown signal
        while (g_running.load(std::memory_order_relaxed)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        fmt::print("\n[SHUTDOWN] Stopping...\n");
        fmt::print("[STATS] Total messages received: {}\n", client.message_count());
        stats.print_summary();

        work_guard.reset();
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
