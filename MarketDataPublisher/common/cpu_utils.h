#pragma once

#include <pthread.h>
#include <sched.h>
#include <fmt/format.h>
#include <system_error>

inline void pin_thread(int core_id) {
    if (core_id < 0) return;

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core_id, &cpuset);

    pthread_t thread = pthread_self();
    int result = pthread_setaffinity_np(thread, sizeof(cpu_set_t), &cpuset);

    if (result != 0) {
        fmt::print(stderr, "Failed to pin thread to core {}: {}\n", core_id, result);
    } else {
        fmt::print("Thread pinned to core {}\n", core_id);
    }
}
