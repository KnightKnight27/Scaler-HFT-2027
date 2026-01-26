#pragma once

#include <atomic>
#include <cstdint>

namespace market_system {

struct CycleClock {
  // ns per CPU cycle (calibrated once)
  std::atomic<double> ns_per_cycle{0.0};
  std::atomic<bool> ready{false};

  static inline uint64_t rdtsc() {
#if defined(__x86_64__)
    unsigned int lo, hi;
    __asm__ __volatile__(
        "rdtscp"
        : "=a"(lo), "=d"(hi)
        :
        : "%rcx");
    return (uint64_t(hi) << 32) | lo;
#else
    return 0;
#endif
  }

  inline uint64_t cycles_to_ns(uint64_t cycles) const {
    return static_cast<uint64_t>(
        cycles * ns_per_cycle.load(std::memory_order_relaxed));
  }

  void start();
};

CycleClock& global_cycle_clock();

} // namespace market_system
