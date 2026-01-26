/**
 * Process B - Market Data Consumer (Shared Memory)
 *
 * Reads market data from the shared memory ring buffer
 * and logs messages with nanosecond timestamps.
 *
 * Performance optimizations:
 * - Lock-free SPSC queue reading
 * - No syscalls in hot path
 * - Spin-wait with backoff for low latency
 * - Optional CPU affinity
 * - Latency measurement
 */

#include <csignal>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <algorithm>
#include <numeric>

#include <fmt/core.h>
#include <fmt/chrono.h>
#include <fmt/color.h>

#include "common.hpp"
#include "logger.hpp"
#include "ring_buffer.hpp"
#include "shared_memory.hpp"

// Global flag for graceful shutdown
static volatile std::sig_atomic_t g_running = 1;
static mds::Logger g_logger;

void signal_handler(int signal) {
    (void)signal;
    g_running = 0;
}

/**
 * Latency Statistics Tracker
 * Tracks min, max, avg, and percentile latencies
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
        if (latency_ns < 0) return;  // Invalid timestamp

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

        g_logger.header("\n=== Latency Statistics ===\n");
        g_logger.stats("Messages received: {}\n", count_);
        g_logger.stats("Min latency:  {:>10} ns ({:.2f} us)\n", min_latency_, min_latency_ / 1000.0);
        g_logger.stats("Max latency:  {:>10} ns ({:.2f} us)\n", max_latency_, max_latency_ / 1000.0);
        g_logger.stats("Avg latency:  {:>10.0f} ns ({:.2f} us)\n", avg, avg / 1000.0);

        // Calculate percentiles if we have samples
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

    void reset() {
        latencies_.clear();
        min_latency_ = INT64_MAX;
        max_latency_ = 0;
        sum_latency_ = 0;
        count_ = 0;
    }

    size_t count() const { return count_; }
};

/**
 * Adaptive spin-wait with backoff
 * Reduces CPU usage when queue is empty while maintaining low latency
 */
class SpinWait {
private:
    int spin_count_ = 0;
    static constexpr int SPIN_THRESHOLD = 1000;
    static constexpr int YIELD_THRESHOLD = 10000;

public:
    void wait() {
        spin_count_++;

        if (spin_count_ < SPIN_THRESHOLD) {
            // Busy spin - lowest latency
            // Use pause instruction to hint CPU
#if defined(__x86_64__) || defined(__i386__)
            __builtin_ia32_pause();
#elif defined(__aarch64__)
            asm volatile("yield");
#endif
        } else if (spin_count_ < YIELD_THRESHOLD) {
            // Yield to other threads
            std::this_thread::yield();
        } else {
            // Sleep briefly to reduce CPU usage
            std::this_thread::sleep_for(std::chrono::microseconds(1));
        }
    }

    void reset() {
        spin_count_ = 0;
    }
};

int main(int argc, char* argv[]) {
    // Set up signal handlers
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // Parse command line arguments
    bool verbose = false;
    int cpu_affinity = -1;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--verbose" || arg == "-v") {
            verbose = true;
        } else if (arg == "--cpu" && i + 1 < argc) {
            cpu_affinity = std::atoi(argv[++i]);
        }
    }

    // Initialize logger
    g_logger.init("shm_consumer");

    g_logger.header("=== Market Data Consumer (Shared Memory) ===\n");
    g_logger.info("Shared Memory: {}\n", mds::SHM_NAME);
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

    // Try to set high thread priority
    if (mds::CpuAffinity::set_thread_priority_high()) {
        g_logger.success("[INFO] Thread priority set to high\n");
    }

    try {
        // Open shared memory
        g_logger.info("[INFO] Opening shared memory...\n");
        mds::SharedMemory shm(mds::SHM_NAME,
                             sizeof(mds::MarketDataRingBuffer),
                             mds::SharedMemory::Mode::OPEN);

        auto* ring_buffer = shm.as<mds::MarketDataRingBuffer>();

        // Prefetch shared memory
        shm.prefetch();

        g_logger.success("[INFO] Connected to shared memory\n");
        g_logger.success("[INFO] Consumer running. Press Ctrl+C to stop.\n\n");

        // Statistics
        LatencyStats latency_stats;
        uint64_t last_sequence = 0;
        uint64_t missed_messages = 0;
        SpinWait spin_wait;

        auto last_print = std::chrono::steady_clock::now();
        mds::MarketData data;

        while (g_running) {
            // Try to pop data from ring buffer
            if (ring_buffer->try_pop(data)) {
                // Calculate latency
                int64_t now_ns = mds::Clock::now_ns();
                int64_t latency_ns = now_ns - data.timestamp_ns;
                latency_stats.record(latency_ns);

                // Check for missed messages
                if (last_sequence > 0 && data.sequence_num > last_sequence + 1) {
                    missed_messages += data.sequence_num - last_sequence - 1;
                }
                last_sequence = data.sequence_num;

                // Log message if verbose
                if (verbose) {
                    g_logger.data("[{}] {} BID={:.2f} ASK={:.2f} (latency: {} ns)\n",
                              mds::Clock::format_timestamp(now_ns),
                              data.instrument,
                              data.bid,
                              data.ask,
                              latency_ns);
                }

                // Reset spin wait on successful read
                spin_wait.reset();
            } else {
                // Buffer empty - wait
                spin_wait.wait();
            }

            // Print periodic statistics
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_print);
            if (elapsed.count() >= 5) {
                g_logger.stats("[{}] Received: {} msgs | Missed: {} | ",
                          mds::Clock::format_timestamp(mds::Clock::now_ns()),
                          latency_stats.count(),
                          missed_messages);

                if (latency_stats.count() > 0) {
                    g_logger.stats("Queue size: ~{}\n", ring_buffer->size());
                } else {
                    g_logger.warn("Waiting for data...\n");
                }

                last_print = now;
            }
        }

        g_logger.info("\n[INFO] Shutting down...\n");
        latency_stats.print_stats();
        g_logger.stats("Missed messages: {}\n", missed_messages);

    } catch (const std::exception& e) {
        g_logger.error("[ERROR] {}\n", e.what());
        g_logger.warn("[HINT] Make sure the publisher is running first.\n");
        return 1;
    }

    return 0;
}