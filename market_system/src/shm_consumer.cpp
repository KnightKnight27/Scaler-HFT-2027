#include "shm_ring.hpp"
#include "cycle_clock.hpp"
#include "thread_affinity.hpp"
#include <fmt/core.h>
#include <chrono>
#include <thread>
#include <vector>
#include <algorithm>
#include <signal.h>

using namespace market_system;

static volatile bool stop = false;
static void handle(int) { stop = true; }

int main() {
  signal(SIGINT, handle);

  if (const char* cpu_env = getenv("SHM_CONSUMER_CPU")) {
    pin_thread_to_cpu(atoi(cpu_env));
  }
  if (const char* numa_env = getenv("PREFERRED_NUMA_NODE")) {
    set_preferred_numa_node(atoi(numa_env));
  }

  global_cycle_clock().start();
  SHMRing ring("market_shm", 1 << 16);

  std::vector<uint64_t> samples;
  samples.reserve(200000);

  while (!stop) {
    Quote q;
    if (ring.pop(q)) {
      uint64_t recv_tsc = CycleClock::rdtsc();
      if (recv_tsc > q.send_tsc) {
        samples.push_back(recv_tsc - q.send_tsc);
      }
      // Log every message with nanosecond timestamp
      // Instrument is always RELIANCE in this assignment
      uint64_t ts_ns = global_cycle_clock().cycles_to_ns(q.send_tsc);
      fmt::print("[{}] RELIANCE BID={:.2f} ASK={:.2f}\n", ts_ns, q.bid, q.ask);
    } else {
#if defined(__x86_64__)
      __builtin_ia32_pause();
#else
      ; // fallback: do nothing
#endif
    }
  }

  // Benchmark/statistics summary removed as requested.
}