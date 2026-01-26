#pragma once
#include "defs.hpp"
#include <x86intrin.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#ifdef __linux__
#include <sched.h>
#endif

namespace rdtsc
{

    // Read Time Stamp Counter directly (no syscall)
    FORCE_INLINE HOT_CODE u64 rdtsc()
    {
        unsigned int lo, hi;
        __asm__ volatile(
            "mfence\n\t" // Memory fence before reading
            "rdtsc\n\t"
            : "=a"(lo), "=d"(hi)
            :
            : "memory");
        return ((u64)hi << 32) | lo;
    }

    // Read Time Stamp Counter with serializing instruction
    FORCE_INLINE HOT_CODE u64 rdtsc_serialized()
    {
        unsigned int lo, hi;
        __asm__ volatile(
            "cpuid\n\t" // Serialize all instructions
            "rdtsc\n\t"
            : "=a"(lo), "=d"(hi)
            :
            : "rbx", "rcx", "memory");
        return ((u64)hi << 32) | lo;
    }

    // Read TSC and processor ID (for multi-socket systems)
    FORCE_INLINE HOT_CODE u64 rdtscp(unsigned int *aux = nullptr)
    {
        unsigned int lo, hi, aux_val;
        __asm__ volatile(
            "rdtscp\n\t"
            : "=a"(lo), "=d"(hi), "=c"(aux_val)
            :
            : "memory");
        if (aux)
            *aux = aux_val;
        return ((u64)hi << 32) | lo;
    }

    // Get TSC frequency (calibrated once at startup)
    FORCE_INLINE HOT_CODE double get_tsc_frequency()
    {
        static double frequency = 0.0;
        static std::atomic<bool> initialized{false};

        if (UNLIKELY(!initialized.load(std::memory_order_acquire)))
        {
            // Calibrate against monotonic clock
            const u64 start_tsc = rdtsc_serialized();
            const auto start_time = std::chrono::steady_clock::now();

            // Wait for ~10ms for accurate calibration
            while (std::chrono::duration_cast<std::chrono::nanoseconds>(
                       std::chrono::steady_clock::now() - start_time)
                       .count() < 10000000)
                ;

            const u64 end_tsc = rdtsc_serialized();
            const auto end_time = std::chrono::steady_clock::now();

            const u64 ns_elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                       end_time - start_time)
                                       .count();
            const u64 tsc_elapsed = end_tsc - start_tsc;

            frequency = static_cast<double>(tsc_elapsed) / ns_elapsed;
            initialized.store(true, std::memory_order_release);
        }

        return frequency;
    }

    // Convert TSC cycles to nanoseconds
    FORCE_INLINE HOT_CODE u64 tsc_to_ns(u64 cycles)
    {
        return static_cast<u64>(cycles / get_tsc_frequency());
    }

    // Convert nanoseconds to TSC cycles
    FORCE_INLINE HOT_CODE u64 ns_to_tsc(u64 nanoseconds)
    {
        return static_cast<u64>(nanoseconds * get_tsc_frequency());
    }

    // Measure function execution time in TSC cycles
    template <typename Func>
    FORCE_INLINE HOT_CODE u64 measure_tsc(Func &&func)
    {
        const u64 start = rdtsc();
        func();
        const u64 end = rdtsc();
        COMPILER_BARRIER();
        return end - start;
    }

    // Get current CPU core ID
    FORCE_INLINE HOT_CODE int get_cpu_id()
    {
#ifdef __linux__
        return sched_getcpu();
#else
        unsigned int aux;
        rdtscp(&aux);
        return aux & 0xFFF; // Lower 12 bits contain processor ID
#endif
    }

    // Check if TSC is invariant (constant rate across all P-states)
    FORCE_INLINE HOT_CODE bool is_tsc_invariant()
    {
#ifdef __linux__
        FILE *fp = fopen("/proc/cpuinfo", "r");
        if (!fp)
            return false;

        char buffer[256];
        while (fgets(buffer, sizeof(buffer), fp))
        {
            if (strstr(buffer, "constant_tsc") != nullptr)
            {
                fclose(fp);
                return true;
            }
        }
        fclose(fp);
#endif
        return false;
    }

} // namespace rdtsc