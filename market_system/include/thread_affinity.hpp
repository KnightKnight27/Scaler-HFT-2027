// Header-only helpers to pin threads to CPU and optionally use libnuma if available.
#pragma once

#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include <dlfcn.h>
#include <vector>
#include <string>
#include <cerrno>
#include <cstring>
#include <fmt/core.h>

namespace market_system {

static inline bool pin_thread_to_cpu(int cpu) {
  cpu_set_t cpus;
  CPU_ZERO(&cpus);
  CPU_SET(cpu, &cpus);
  int r = pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpus);
  if (r != 0) {
    fmt::print(stderr, "pin_thread_to_cpu: failed to set affinity: {}\n", strerror(r));
    return false;
  }
  return true;
}

// Try to use libnuma at runtime to set preferred node. Returns true if succeeded or not available but not fatal.
static inline bool set_preferred_numa_node(int node) {
  void* handle = dlopen("libnuma.so", RTLD_LAZY);
  if (!handle) return false;
  using numa_available_fn = int (*)();
  using numa_set_preferred_fn = void (*)(int);
  auto numa_avail = (numa_available_fn)dlsym(handle, "numa_available");
  auto numa_set_pref = (numa_set_preferred_fn)dlsym(handle, "numa_set_preferred");
  if (!numa_avail || !numa_set_pref) {
    dlclose(handle);
    return false;
  }
  if (numa_avail() < 0) {
    dlclose(handle);
    return false;
  }
  numa_set_pref(node);
  dlclose(handle);
  return true;
}

} // namespace market_system
