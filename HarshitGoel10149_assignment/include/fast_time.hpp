#pragma once
#include "defs.hpp"
#include "rdtsc.hpp"
#include <atomic>
#include <thread>
#include <chrono>
#include <pthread.h>
#include <sched.h>
#include <time.h>

class FastTime
{
private:
    static inline std::atomic<u64> base_ns_{0};
    static inline std::atomic<u64> base_tsc_{0};
    static inline std::atomic<double> tsc_to_ns_{0.0};
    static inline std::thread calibration_thread_;
    static inline std::atomic<bool> running_{false};

    FORCE_INLINE HOT_CODE static void calibrate_once()
    {
        // Initial calibration (more accurate)
        const u64 tsc1 = rdtsc::rdtsc_serialized();
        const auto start = std::chrono::steady_clock::now();

        // Measure for 5ms
        while (std::chrono::duration_cast<std::chrono::nanoseconds>(
                   std::chrono::steady_clock::now() - start)
                   .count() < 5000000)
            ;

        const u64 tsc2 = rdtsc::rdtsc_serialized();
        const auto end = std::chrono::steady_clock::now();

        const u64 ns_elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   end - start)
                                   .count();
        const u64 tsc_elapsed = tsc2 - tsc1;

        double frequency = static_cast<double>(tsc_elapsed) / ns_elapsed;

        base_tsc_.store(tsc2, std::memory_order_release);
        base_ns_.store(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                end.time_since_epoch())
                .count(),
            std::memory_order_release);
        tsc_to_ns_.store(1.0 / frequency, std::memory_order_release);
    }

    static void calibration_loop()
    {
        // Set real-time priority
        struct sched_param param{};
        param.sched_priority = 99;
        pthread_setschedparam(pthread_self(), SCHED_FIFO, &param);

        // Pin to CPU 0
        cpu_set_t cpuset;
        CPU_ZERO(&cpuset);
        CPU_SET(0, &cpuset);
        pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset);

        while (running_.load(std::memory_order_acquire))
        {
            calibrate_once();

            // Sleep with microsecond precision
            struct timespec ts{};
            ts.tv_sec = 0;
            ts.tv_nsec = 100000; // 100μs
            nanosleep(&ts, nullptr);
        }
    }

public:
    // Initialize the clock system
    static void init()
    {
        if (running_.exchange(true, std::memory_order_acq_rel))
        {
            return; // Already initialized
        }

        // Perform initial calibration
        calibrate_once();

        // Start background calibration thread
        calibration_thread_ = std::thread(calibration_loop);
        calibration_thread_.detach();

        // Wait for calibration to stabilize
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // Shutdown the clock system
    static void shutdown()
    {
        running_.store(false, std::memory_order_release);
        if (calibration_thread_.joinable())
        {
            calibration_thread_.join();
        }
    }

    // Get current time in nanoseconds (NO syscalls in hot path)
    FORCE_INLINE HOT_CODE static u64 now_ns()
    {
        const u64 current_tsc = rdtsc::rdtsc();
        const u64 base_tsc = base_tsc_.load(std::memory_order_acquire);
        const u64 base_ns = base_ns_.load(std::memory_order_acquire);
        const double tsc_to_ns = tsc_to_ns_.load(std::memory_order_acquire);

        if (UNLIKELY(current_tsc < base_tsc))
        {
            // TSC wrapped or calibration issue
            return base_ns;
        }

        const u64 delta = current_tsc - base_tsc;
        return base_ns + static_cast<u64>(delta * tsc_to_ns);
    }

    // Get current time in microseconds
    FORCE_INLINE HOT_CODE static u64 now_us()
    {
        return now_ns() / 1000;
    }

    // Get current time in milliseconds
    FORCE_INLINE HOT_CODE static u64 now_ms()
    {
        return now_ns() / 1000000;
    }

    // Measure elapsed time between two TSC readings
    FORCE_INLINE HOT_CODE static u64 elapsed_ns(u64 start_tsc, u64 end_tsc)
    {
        const double tsc_to_ns = tsc_to_ns_.load(std::memory_order_acquire);
        const u64 delta = end_tsc - start_tsc;
        return static_cast<u64>(delta * tsc_to_ns);
    }

    // Get timestamp with CPU core ID encoded
    FORCE_INLINE HOT_CODE static u64 now_ns_with_core()
    {
        unsigned int aux;
        const u64 tsc = rdtsc::rdtscp(&aux);
        const u64 base_tsc = base_tsc_.load(std::memory_order_acquire);
        const u64 base_ns = base_ns_.load(std::memory_order_acquire);
        const double tsc_to_ns = tsc_to_ns_.load(std::memory_order_acquire);

        const u64 delta = tsc - base_tsc;
        const u64 ns = base_ns + static_cast<u64>(delta * tsc_to_ns);

        // Encode: high 52 bits = nanoseconds, low 12 bits = CPU ID
        return (ns << 12) | (aux & 0xFFF);
    }

    // Extract CPU ID from encoded timestamp
    FORCE_INLINE HOT_CODE static int extract_cpu_id(u64 encoded_time)
    {
        return encoded_time & 0xFFF;
    }

    // Extract nanoseconds from encoded timestamp
    FORCE_INLINE HOT_CODE static u64 extract_ns(u64 encoded_time)
    {
        return encoded_time >> 12;
    }

    // Check clock drift (for monitoring)
    static double get_clock_drift()
    {
        const auto sys_ns = static_cast<u64>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                 std::chrono::steady_clock::now().time_since_epoch())
                                                 .count());
        const u64 fast_ns = now_ns();

        if (sys_ns > fast_ns)
        {
            return static_cast<double>(sys_ns - fast_ns);
        }
        else
        {
            return -static_cast<double>(fast_ns - sys_ns);
        }
    }
};

// RAII wrapper for FastTime initialization
class FastTimeInitializer
{
public:
    FastTimeInitializer()
    {
        FastTime::init();
    }

    ~FastTimeInitializer()
    {
        FastTime::shutdown();
    }

    FastTimeInitializer(const FastTimeInitializer &) = delete;
    FastTimeInitializer &operator=(const FastTimeInitializer &) = delete;
};