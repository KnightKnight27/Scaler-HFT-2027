// SHM Consumer - Lock-free SPSC ring buffer reader
#include <fmt/core.h>
#include <csignal>
#include <ctime>
#include "cycle_clock.hpp"
#include "shm_ring.hpp"
#include "thread_affinity.hpp"

using namespace market_system;

static volatile bool g_running = true;
static void sig_handler(int) { g_running = false; }

inline void cpu_pause() {
#if defined(__x86_64__)
    __builtin_ia32_pause();
#endif
}

// RDTSC-based timestamp with cached localtime (1 syscall/sec)
struct FastClock {
    std::tm cached_tm{};
    uint64_t cached_sec{0};
    void format_time(uint64_t ns, int& h, int& m, int& s, uint64_t& ns_part) {
        uint64_t sec = ns / 1'000'000'000ULL;
        ns_part = ns % 1'000'000'000ULL;
        if (sec != cached_sec) {
            cached_sec = sec;
            cached_tm = *std::localtime(reinterpret_cast<std::time_t*>(&sec));
        }
        h = cached_tm.tm_hour;
        m = cached_tm.tm_min;
        s = cached_tm.tm_sec;
    }
};

int main() {
    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);

    apply_affinity_from_env("SHM_CONSUMER_CPU", "NUMA_NODE");
    if (!getenv("SHM_CONSUMER_CPU")) pin_to_cpu(2);

    global_cycle_clock().start();
    SHMRing ring("market_data", 1 << 16);
    fmt::print("[SHM] Connected to ring buffer\n");

    FastClock clock;

    while (g_running) {
        Quote q;
        if (ring.pop(q)) {
            uint64_t now_ns = global_cycle_clock().now_ns();
            int h, m, s;
            uint64_t ns_part;
            clock.format_time(now_ns, h, m, s, ns_part);
            fmt::print("[SHM] [{:02d}:{:02d}:{:02d}.{:09d}] {} BID={:.2f} ASK={:.2f}\n",
                h, m, s, ns_part, q.instrument, q.bid, q.ask);
        } else {
            cpu_pause();
        }
    }

    global_cycle_clock().stop();
    return 0;
}