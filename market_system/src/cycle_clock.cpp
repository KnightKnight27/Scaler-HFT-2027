#include "cycle_clock.hpp"
#include <time.h>
#include <thread>
#include <chrono>

using namespace market_system;

CycleClock& market_system::global_cycle_clock() {
  static CycleClock inst;
  return inst;
}

// System clock (cold path only)
static inline uint64_t now_ns_sys() {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
  return uint64_t(ts.tv_sec) * 1000000000ULL + uint64_t(ts.tv_nsec);
}

void CycleClock::start() {
  // Already calibrated
  if (ready.load(std::memory_order_acquire)) {
    return;
  }

  // Take two samples far enough apart
  uint64_t c1 = rdtsc();
  uint64_t t1 = now_ns_sys();

  std::this_thread::sleep_for(std::chrono::milliseconds(2));

  uint64_t c2 = rdtsc();
  uint64_t t2 = now_ns_sys();

  uint64_t dc = c2 - c1;
  uint64_t dt = t2 - t1;

  if (dc == 0 || dt == 0) {
    ns_per_cycle.store(0.0, std::memory_order_release);
    ready.store(true, std::memory_order_release);
    return;
  }

  double scale = double(dt) / double(dc);

  ns_per_cycle.store(scale, std::memory_order_release);
  ready.store(true, std::memory_order_release);
}