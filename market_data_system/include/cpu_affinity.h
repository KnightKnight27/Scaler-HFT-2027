// CPU Affinity - pins process to specific CPU core
#pragma once

#ifdef __linux__
#include <sched.h>
#endif

inline void pin_to_cpu([[maybe_unused]] int cpu_id) {
#ifdef __linux__
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);
    sched_setaffinity(0, sizeof(cpuset), &cpuset);
#endif
}
