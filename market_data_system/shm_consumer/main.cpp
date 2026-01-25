#include <fmt/core.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <thread>
#include <algorithm>
#include <vector>
#include <numeric>

#include "../common/message.hpp"
#include "../common/ring_buffer.hpp"
#include "../common/shared_memory.hpp"
#include "../common/fast_timestamp.hpp"
#include "../common/cpu_affinity.hpp"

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

        // Calculate percentiles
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

    void reset() {
        latencies_.clear();
        total_latency_ = 0;
        count_ = 0;
        min_latency_ = INT64_MAX;
        max_latency_ = 0;
    }

private:
    std::vector<int64_t> latencies_;
    int64_t total_latency_ = 0;
    uint64_t count_ = 0;
    int64_t min_latency_ = INT64_MAX;
    int64_t max_latency_ = 0;
};

int main(int argc, char* argv[]) {
    // Set up signal handling
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("╔══════════════════════════════════════════════════════════╗\n");
    fmt::print("║     Market Data Consumer - Shared Memory (Process B)    ║\n");
    fmt::print("╚══════════════════════════════════════════════════════════╝\n\n");

    // Parse command line args
    int cpu_core = 2;  // Default to core 2 (different from publisher)
    bool verbose = false;
    bool busy_wait = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--cpu" && i + 1 < argc) {
            cpu_core = std::stoi(argv[++i]);
        } else if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        } else if (arg == "--busy-wait") {
            busy_wait = true;
        } else if (arg == "--help") {
            fmt::print("Usage: {} [options]\n", argv[0]);
            fmt::print("  --cpu <n>     Pin to CPU core n (default: 2)\n");
            fmt::print("  -v, --verbose Print every message\n");
            fmt::print("  --busy-wait   Use busy-wait loop (lower latency, more CPU)\n");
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

        // Open shared memory (as consumer, not creator)
        fmt::print("[INIT] Waiting for shared memory...\n");

        SharedMemory* shm = nullptr;
        int retries = 0;
        while (g_running.load(std::memory_order_relaxed) && shm == nullptr) {
            try {
                shm = new SharedMemory(sizeof(RingBuffer), false);
            } catch (const std::exception&) {
                if (++retries % 10 == 0) {
                    fmt::print("[WAIT] Still waiting for publisher... ({}s)\n", retries / 10);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }

        if (!shm) {
            fmt::print("[EXIT] Shutdown before connecting\n");
            return 0;
        }

        RingBuffer* ring_buffer = shm->get_as<RingBuffer>();
        fmt::print("[INIT] Connected to shared memory ring buffer\n");
        fmt::print("[RUN] Consuming market data... (Ctrl+C to stop)\n\n");

        uint64_t msg_count = 0;
        uint64_t empty_polls = 0;
        Message msg;
        LatencyStats stats;
        int64_t last_report_time = get_realtime_timestamp_ns();

        while (g_running.load(std::memory_order_relaxed)) {
            if (ring_buffer->pop(msg)) {
                // Calculate latency
                int64_t receive_time = get_realtime_timestamp_ns();
                int64_t latency_ns = receive_time - msg.timestamp_ns;
                stats.record(latency_ns);

                if (verbose) {
                    fmt::print("{} {} BID={:.2f} ASK={:.2f} [lat: {} ns]\n",
                               format_timestamp_fast(msg.timestamp_ns),
                               msg.instrument,
                               msg.bid,
                               msg.ask,
                               latency_ns);
                }

                ++msg_count;
                empty_polls = 0;

                // Report stats every second
                int64_t now = get_realtime_timestamp_ns();
                if (now - last_report_time >= 1'000'000'000LL) {
                    double rate = static_cast<double>(msg_count) /
                                  ((now - last_report_time) / 1e9);
                    fmt::print("{} [SHM] msgs={} rate={:.0f}/s\n",
                               format_timestamp_fast(now), msg_count, rate);
                    last_report_time = now;
                }
            } else {
                // Buffer empty
                ++empty_polls;

                if (busy_wait) {
                    // Busy wait with pause instruction
                    cpu_pause();
                } else {
                    // Adaptive sleep to reduce CPU usage
                    if (empty_polls > 1000) {
                        std::this_thread::sleep_for(std::chrono::microseconds(10));
                        empty_polls = 0;
                    } else {
                        cpu_pause();
                    }
                }
            }
        }

        fmt::print("\n[SHUTDOWN] Stopping...\n");
        fmt::print("[STATS] Total messages received: {}\n", msg_count);
        stats.print_summary();

        delete shm;

    } catch (const std::exception& e) {
        fmt::print(stderr, "[ERROR] {}\n", e.what());
        return 1;
    }

    return 0;
}
