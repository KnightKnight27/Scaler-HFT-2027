#pragma once

#include <cstdint>
#include <thread>

#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/thread_policy.h>
#include <pthread.h>
#else
#include <sched.h>
#include <pthread.h>
#endif

namespace market_data {

// Set CPU affinity for the current thread
// Returns true on success, false on failure
inline bool set_cpu_affinity(int cpu_id) {
#ifdef __APPLE__
    // macOS uses thread affinity tags (hints, not strict binding)
    // The OS tries to keep threads with the same tag on the same core
    thread_affinity_policy_data_t policy = { cpu_id };
    thread_port_t thread = pthread_mach_thread_np(pthread_self());
    kern_return_t ret = thread_policy_set(
        thread,
        THREAD_AFFINITY_POLICY,
        reinterpret_cast<thread_policy_t>(&policy),
        THREAD_AFFINITY_POLICY_COUNT
    );
    return ret == KERN_SUCCESS;
#else
    // Linux uses strict CPU affinity
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);
    int ret = pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset);
    return ret == 0;
#endif
}

// Set thread to real-time priority (requires root on Linux)
inline bool set_realtime_priority() {
#ifdef __APPLE__
    // macOS: Set thread to time-critical
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO);
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) == 0;
#else
    // Linux: SCHED_FIFO with high priority
    struct sched_param param;
    param.sched_priority = 99;  // Max priority for SCHED_FIFO
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) == 0;
#endif
}

// Get number of available CPUs
inline int get_cpu_count() {
    return static_cast<int>(std::thread::hardware_concurrency());
}

} // namespace market_data
