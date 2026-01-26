#pragma once
// CPU affinity and NUMA helpers for low-latency
#include <pthread.h>
#include <sched.h>
#include <dlfcn.h>
#include <cstring>
#include <cstdlib>

namespace market_system {

// Pin thread to CPU core (reduces context switches)
inline bool pin_to_cpu(int cpu) {
    cpu_set_t cpus;
    CPU_ZERO(&cpus);
    CPU_SET(cpu, &cpus);
    return pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpus) == 0;
}

// Set NUMA node preference (allocates memory locally)
inline bool set_numa_node(int node) {
    void* handle = dlopen("libnuma.so.1", RTLD_LAZY);
    if (!handle) handle = dlopen("libnuma.so", RTLD_LAZY);
    if (!handle) return false;

    auto numa_avail = (int(*)())dlsym(handle, "numa_available");
    auto numa_set_pref = (void(*)(int))dlsym(handle, "numa_set_preferred");

    if (!numa_avail || !numa_set_pref || numa_avail() < 0) {
        dlclose(handle);
        return false;
    }
    numa_set_pref(node);
    dlclose(handle);
    return true;
}

// Apply affinity from environment variables
inline void apply_affinity_from_env(const char* cpu_env, const char* numa_env = nullptr) {
    if (const char* cpu = getenv(cpu_env))
        pin_to_cpu(atoi(cpu));
    if (numa_env)
        if (const char* node = getenv(numa_env))
            set_numa_node(atoi(node));
}

}
