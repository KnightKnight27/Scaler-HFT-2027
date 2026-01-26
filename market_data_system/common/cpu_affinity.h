#pragma once

#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include <cerrno>
#include <fmt/format.h>

#ifdef __linux__
#include <sys/syscall.h>
#endif

#ifdef __APPLE__
#include <mach/thread_policy.h>
#include <mach/thread_act.h>
extern "C" {
    kern_return_t thread_policy_set(
        thread_t thread,
        thread_policy_flavor_t flavor,
        thread_policy_t policy_info,
        mach_msg_type_number_t count);
}
#endif

/// CPU affinity and real-time priority manager for HFT
/// Pins threads to specific cores and sets real-time scheduling
class CPUAffinityManager {
public:
    /// Pin current thread to a specific CPU core
    /// Returns true if successful
    static bool pin_to_core(int core_id) {
        #ifdef __linux__
        cpu_set_t cpuset;
        CPU_ZERO(&cpuset);
        CPU_SET(core_id, &cpuset);

        pid_t tid = syscall(SYS_gettid);
        if (sched_setaffinity(tid, sizeof(cpu_set_t), &cpuset) == 0) {
            fmt::print("[INFO] Thread pinned to core {}\n", core_id);
            return true;
        } else {
            fmt::print(stderr, "[WARN] Failed to pin to core {}: {}\n",
                      core_id, strerror(errno));
            return false;
        }
        #elif defined(__APPLE__)
        // macOS affinity hint (not as strong as Linux)
        thread_affinity_policy_data_t policy = { core_id };
        thread_port_t mach_thread = pthread_mach_thread_np(pthread_self());
        kern_return_t ret = thread_policy_set(
            mach_thread,
            THREAD_AFFINITY_POLICY,
            (thread_policy_t)&policy,
            THREAD_AFFINITY_POLICY_COUNT);

        if (ret == KERN_SUCCESS) {
            fmt::print("[INFO] Thread affinity hint set to core {}\n", core_id);
            return true;
        } else {
            fmt::print(stderr, "[WARN] Failed to set affinity to core {}\n", core_id);
            return false;
        }
        #else
        fmt::print(stderr, "[WARN] CPU affinity not supported on this platform\n");
        return false;
        #endif
    }

    /// Set real-time scheduling priority for current thread
    /// priority: 1 (low) to 99 (high), typical HFT uses 90-99
    /// Requires root/CAP_SYS_NICE capability
    /// Returns true if successful
    static bool set_realtime_priority(int priority [[maybe_unused]] = 99) {
        #ifdef __linux__
        struct sched_param param;
        param.sched_priority = priority;

        if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) == 0) {
            fmt::print("[INFO] Real-time priority set to {}\n", priority);
            return true;
        } else {
            fmt::print(stderr, "[WARN] Failed to set real-time priority: {}\n",
                      strerror(errno));
            fmt::print(stderr, "[HINT] Try running with sudo for real-time priority\n");
            return false;
        }
        #else
        fmt::print(stderr, "[WARN] Real-time priority not fully supported on this platform\n");
        return false;
        #endif
    }

    /// Get number of available CPU cores
    static int get_num_cores() {
        return static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN));
    }

    /// Verify current thread's CPU affinity
    static int get_current_core() {
        #ifdef __linux__
        return sched_getcpu();
        #else
        return -1;  // Not available on non-Linux
        #endif
    }
};
