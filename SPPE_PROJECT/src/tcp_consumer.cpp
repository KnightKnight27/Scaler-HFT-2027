/**
 * Process C - Market Data Consumer (TCP)
 *
 * Connects to the publisher via TCP loopback and
 * logs received JSON messages with nanosecond timestamps.
 *
 * Performance optimizations:
 * - TCP_NODELAY for immediate data delivery
 * - Buffered reading for efficiency
 * - JSON parsing with error handling
 * - Latency measurement from embedded timestamp
 */

#include <csignal>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <algorithm>

#include <fmt/core.h>
#include <fmt/chrono.h>
#include <fmt/color.h>
#include <nlohmann/json.hpp>

#include "common.hpp"
#include "logger.hpp"
#include "tcp_client.hpp"

using json = nlohmann::json;

// Global flag for graceful shutdown
static volatile std::sig_atomic_t g_running = 1;
static mds::Logger g_logger;

void signal_handler(int signal) {
    (void)signal;
    g_running = 0;
}

/**
 * Latency Statistics Tracker
 */
class LatencyStats {
private:
    std::vector<int64_t> latencies_;
    int64_t min_latency_ = INT64_MAX;
    int64_t max_latency_ = 0;
    int64_t sum_latency_ = 0;
    size_t count_ = 0;

    static constexpr size_t SAMPLE_SIZE = 10000;

public:
    void record(int64_t latency_ns) {
        if (latency_ns < 0) return;

        min_latency_ = std::min(min_latency_, latency_ns);
        max_latency_ = std::max(max_latency_, latency_ns);
        sum_latency_ += latency_ns;
        count_++;

        if (latencies_.size() < SAMPLE_SIZE) {
            latencies_.push_back(latency_ns);
        }
    }

    void print_stats() const {
        if (count_ == 0) {
            g_logger.warn("[STATS] No data received\n");
            return;
        }

        double avg = static_cast<double>(sum_latency_) / count_;

        g_logger.header("\n=== Latency Statistics (TCP) ===\n");
        g_logger.stats("Messages received: {}\n", count_);
        g_logger.stats("Min latency:  {:>10} ns ({:.2f} us)\n", min_latency_, min_latency_ / 1000.0);
        g_logger.stats("Max latency:  {:>10} ns ({:.2f} us)\n", max_latency_, max_latency_ / 1000.0);
        g_logger.stats("Avg latency:  {:>10.0f} ns ({:.2f} us)\n", avg, avg / 1000.0);

        if (!latencies_.empty()) {
            std::vector<int64_t> sorted = latencies_;
            std::sort(sorted.begin(), sorted.end());

            auto percentile = [&sorted](double p) -> int64_t {
                size_t idx = static_cast<size_t>(sorted.size() * p / 100.0);
                return sorted[std::min(idx, sorted.size() - 1)];
            };

            g_logger.stats("P50 latency:  {:>10} ns ({:.2f} us)\n", percentile(50), percentile(50) / 1000.0);
            g_logger.stats("P90 latency:  {:>10} ns ({:.2f} us)\n", percentile(90), percentile(90) / 1000.0);
            g_logger.stats("P99 latency:  {:>10} ns ({:.2f} us)\n", percentile(99), percentile(99) / 1000.0);
            g_logger.stats("P99.9 latency:{:>10} ns ({:.2f} us)\n", percentile(99.9), percentile(99.9) / 1000.0);
        }
    }

    size_t count() const { return count_; }
};

/**
 * Parse JSON market data message
 */
struct ParsedMarketData {
    std::string instrument;
    double bid = 0.0;
    double ask = 0.0;
    int64_t timestamp_ns = 0;
    uint64_t sequence = 0;
    bool valid = false;
};

ParsedMarketData parse_market_data(const std::string& json_str) {
    ParsedMarketData result;

    try {
        json j = json::parse(json_str);

        result.instrument = j.value("instrument", "");
        result.bid = j.value("bid", 0.0);
        result.ask = j.value("ask", 0.0);
        result.timestamp_ns = j.value("timestamp_ns", int64_t(0));
        result.sequence = j.value("sequence", uint64_t(0));
        result.valid = !result.instrument.empty();

    } catch (const json::exception& e) {
        result.valid = false;
    }

    return result;
}

int main(int argc, char* argv[]) {
    // Set up signal handlers
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // Parse command line arguments
    bool verbose = false;
    int cpu_affinity = -1;
    int reconnect_delay_ms = 1000;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--verbose" || arg == "-v") {
            verbose = true;
        } else if (arg == "--cpu" && i + 1 < argc) {
            cpu_affinity = std::atoi(argv[++i]);
        } else if (arg == "--reconnect" && i + 1 < argc) {
            reconnect_delay_ms = std::atoi(argv[++i]);
        }
    }

    // Initialize logger
    g_logger.init("tcp_consumer");

    g_logger.header("=== Market Data Consumer (TCP) ===\n");
    g_logger.info("Server: {}:{}\n", mds::TCP_HOST, mds::TCP_PORT);
    g_logger.info("Verbose: {}\n", verbose ? "yes" : "no");
    g_logger.print("\n");

    // Set CPU affinity if requested
    if (cpu_affinity >= 0) {
        if (mds::CpuAffinity::set_affinity(cpu_affinity)) {
            g_logger.success("[INFO] CPU affinity set to core {}\n", cpu_affinity);
        } else {
            g_logger.warn("[WARN] Failed to set CPU affinity\n");
        }
    }

    // Statistics
    LatencyStats latency_stats;
    uint64_t last_sequence = 0;
    uint64_t missed_messages = 0;
    uint64_t parse_errors = 0;

    while (g_running) {
        g_logger.info("[INFO] Connecting to {}:{}...\n", mds::TCP_HOST, mds::TCP_PORT);

        mds::TcpClient client(mds::TCP_HOST, mds::TCP_PORT);

        if (!client.connect(true)) {  // Blocking mode
            g_logger.warn("[WARN] Connection failed, retrying in {} ms...\n", reconnect_delay_ms);
            std::this_thread::sleep_for(std::chrono::milliseconds(reconnect_delay_ms));
            continue;
        }

        g_logger.success("[INFO] Connected to server\n");
        g_logger.success("[INFO] Consumer running. Press Ctrl+C to stop.\n\n");

        auto last_print = std::chrono::steady_clock::now();
        std::string line;

        while (g_running && client.is_connected()) {
            // Try to receive a line (JSON message)
            if (client.receive_line(line)) {
                int64_t receive_time = mds::Clock::now_ns();

                // Parse JSON
                auto data = parse_market_data(line);

                if (data.valid) {
                    // Calculate latency
                    int64_t latency_ns = receive_time - data.timestamp_ns;
                    latency_stats.record(latency_ns);

                    // Check for missed messages
                    if (last_sequence > 0 && data.sequence > last_sequence + 1) {
                        missed_messages += data.sequence - last_sequence - 1;
                    }
                    last_sequence = data.sequence;

                    // Log if verbose
                    if (verbose) {
                        g_logger.data("[{}] {} BID={:.2f} ASK={:.2f} (latency: {} ns)\n",
                                  mds::Clock::format_timestamp(receive_time),
                                  data.instrument,
                                  data.bid,
                                  data.ask,
                                  latency_ns);
                    }
                } else {
                    parse_errors++;
                    if (verbose) {
                        g_logger.warn("[WARN] Failed to parse: {}\n", line);
                    }
                }
            } else {
                // No data available, yield briefly
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }

            // Print periodic statistics
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_print);
            if (elapsed.count() >= 5) {
                g_logger.stats("[{}] Received: {} msgs | Missed: {} | Parse errors: {}\n",
                          mds::Clock::format_timestamp(mds::Clock::now_ns()),
                          latency_stats.count(),
                          missed_messages,
                          parse_errors);

                last_print = now;
            }
        }

        if (!client.is_connected() && g_running) {
            g_logger.warn("[WARN] Disconnected from server, reconnecting...\n");
            std::this_thread::sleep_for(std::chrono::milliseconds(reconnect_delay_ms));
        }
    }

    g_logger.info("\n[INFO] Shutting down...\n");
    latency_stats.print_stats();
    g_logger.stats("Missed messages: {}\n", missed_messages);
    g_logger.stats("Parse errors: {}\n", parse_errors);

    return 0;
}