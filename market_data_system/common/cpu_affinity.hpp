#pragma once
#include <thread>
#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/thread_policy.h>
#endif
#include <pthread.h>
#include <sched.h>

namespace market_data {

inline bool set_cpu_affinity(int cpu_id) {
#ifdef __APPLE__
    thread_affinity_policy_data_t policy = { cpu_id };
    return thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_AFFINITY_POLICY,
        reinterpret_cast<thread_policy_t>(&policy), THREAD_AFFINITY_POLICY_COUNT) == KERN_SUCCESS;
#else
    cpu_set_t cpuset; CPU_ZERO(&cpuset); CPU_SET(cpu_id, &cpuset);
    return pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset) == 0;
#endif
}

inline bool set_realtime_priority() {
    struct sched_param param;
    param.sched_priority = sched_get_priority_max(SCHED_FIFO);
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) == 0;
}

inline int get_cpu_count() { return static_cast<int>(std::thread::hardware_concurrency()); }

} // namespace market_data
