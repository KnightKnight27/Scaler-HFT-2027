#include "shm_ring.hpp"
#include "cycle_clock.hpp"

#include <fmt/core.h>
#include <vector>
#include <algorithm>
#include <chrono>
#include <string>

using namespace market_system;

int main(int argc, char** argv) {
  if (argc < 2) {
    fmt::print("Usage: {} [shm]\n", argv[0]);
    return 1;
  }

  bool use_shm = (std::string(argv[1]) == "shm");
  int run_secs = (argc > 2) ? std::stoi(argv[2]) : 2;

  global_cycle_clock().start();

  fmt::print("[BENCHMARK] Mode={} Duration={}s\n",
             use_shm ? "SHM" : "TCP", run_secs);

  std::vector<uint64_t> latency_cycles;
  latency_cycles.reserve(500000);

  auto start = CycleClock::rdtsc();
  auto end   = start + uint64_t(run_secs * 2e9); // approx, good enough

  if (use_shm) {
    SHMRing ring("market_shm", 1 << 16);
    Quote q;

    while (CycleClock::rdtsc() < end) {
      if (ring.pop(q)) {
        uint64_t recv = CycleClock::rdtsc();
        latency_cycles.push_back(recv - q.send_tsc);
      }
    }
  } else {
    fmt::print("TCP benchmarking should be done via tcp_consumer\n");
    return 0;
  }

  std::sort(latency_cycles.begin(), latency_cycles.end());

  double ns_per_cycle =
      global_cycle_clock().ns_per_cycle.load(std::memory_order_acquire);

  auto pct = [&](int p) {
    return latency_cycles[latency_cycles.size() * p / 100];
  };

  fmt::print(
      "\n================ BENCHMARK RESULTS ================\n"
      "Samples: {}\n"
      "p50: {} ns\n"
      "p90: {} ns\n"
      "p99: {} ns\n"
      "==================================================\n",
      latency_cycles.size(),
      uint64_t(pct(50) * ns_per_cycle),
      uint64_t(pct(90) * ns_per_cycle),
      uint64_t(pct(99) * ns_per_cycle));
}