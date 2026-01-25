#include <fmt/core.h>
#include <atomic>
#include <csignal>
#include <thread>
#include <algorithm>
#include <vector>
#include "../common/message.hpp"
#include "../common/ring_buffer.hpp"
#include "../common/shared_memory.hpp"
#include "../common/timestamp.hpp"
#include "../common/cpu_affinity.hpp"

using namespace market_data;

static std::atomic<bool> g_running{true};
void signal_handler(int) { g_running.store(false, std::memory_order_relaxed); }

class LatencyStats {
public:
    void record(int64_t lat) {
        lats_.push_back(lat); total_ += lat;
        if (lat < min_) min_ = lat; if (lat > max_) max_ = lat;
    }
    void print() const {
        if (lats_.empty()) return;
        auto sorted = lats_; std::sort(sorted.begin(), sorted.end());
        fmt::print("\nLatency: min={} max={} avg={:.0f} p50={} p95={} p99={} ns\n",
            min_, max_, (double)total_/lats_.size(),
            sorted[sorted.size()*50/100], sorted[sorted.size()*95/100], sorted[sorted.size()*99/100]);
    }
private:
    std::vector<int64_t> lats_;
    int64_t total_ = 0, min_ = INT64_MAX, max_ = 0;
};

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signal_handler); std::signal(SIGTERM, signal_handler);
    int cpu = 2; bool verbose = false, busy = false;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--cpu" && i+1 < argc) cpu = std::stoi(argv[++i]);
        else if (arg == "-v") verbose = true;
        else if (arg == "--busy") busy = true;
    }
    try {
        set_cpu_affinity(cpu); set_realtime_priority();
        SharedMemory* shm = nullptr;
        while (g_running && !shm) {
            try { shm = new SharedMemory(sizeof(RingBuffer), false); }
            catch (...) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); }
        }
        if (!shm) return 0;
        RingBuffer* rb = shm->get_as<RingBuffer>();
        fmt::print("SHM Consumer connected (Ctrl+C to stop)\n");
        uint64_t cnt = 0, empty = 0; Message m; LatencyStats stats;
        int64_t last = get_timestamp_ns();
        while (g_running.load(std::memory_order_relaxed)) {
            if (rb->pop(m)) {
                int64_t lat = get_timestamp_ns() - m.timestamp_ns;
                stats.record(lat);
                if (verbose) fmt::print("{} {} BID={:.2f} ASK={:.2f} lat={}ns\n", format_timestamp(m.timestamp_ns), m.instrument, m.bid, m.ask, lat);
                ++cnt; empty = 0;
                int64_t now = get_timestamp_ns();
                if (now - last >= 1'000'000'000LL) { fmt::print("{} msgs={}\n", format_timestamp(now), cnt); last = now; }
            } else {
                if (busy) cpu_pause();
                else if (++empty > 1000) { std::this_thread::sleep_for(std::chrono::microseconds(10)); empty = 0; }
                else cpu_pause();
            }
        }
        fmt::print("Total: {}\n", cnt); stats.print();
        delete shm;
    } catch (const std::exception& e) { fmt::print(stderr, "Error: {}\n", e.what()); return 1; }
    return 0;
}
