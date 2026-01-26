#include "cycle_clock.hpp"
#include <chrono>
#include <time.h>
#include <fmt/core.h>

namespace market_system {

// Global singleton
CycleClock& global_cycle_clock() {
    static CycleClock instance;
    return instance;
}

// Get system time in nanoseconds (uses clock_gettime syscall)
// CLOCK_REALTIME is synchronized by NTP
static inline uint64_t system_time_ns() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1'000'000'000ULL + 
           static_cast<uint64_t>(ts.tv_nsec);
}

CycleClock::~CycleClock() {
    stop();
}

void CycleClock::calibrate() {
    // Measure ns_per_cycle and anchor to wall-clock epoch
    // This ensures cross-process timestamps are comparable
    
    uint64_t cycles_start = rdtsc();
    uint64_t time_start = system_time_ns();
    
    // Sleep for 10ms to get accurate measurement
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    
    uint64_t cycles_end = rdtsc();
    uint64_t time_end = system_time_ns();
    
    uint64_t delta_cycles = cycles_end - cycles_start;
    uint64_t delta_ns = time_end - time_start;
    
    if (delta_cycles > 0 && delta_ns > 0) {
        double ratio = static_cast<double>(delta_ns) / static_cast<double>(delta_cycles);
        ns_per_cycle_.store(ratio, std::memory_order_release);
        
        // Anchor RDTSC to wall-clock: take snapshot of both
        uint64_t tsc_now = rdtsc();
        uint64_t time_now = system_time_ns();
        tsc_epoch_.store(tsc_now, std::memory_order_release);
        time_epoch_.store(time_now, std::memory_order_release);
        
        fmt::print("[CycleClock] Calibrated: {:.6f} ns/cycle (CPU ~{:.2f} GHz)\n",
                   ratio, 1.0 / ratio);
    }
}

void CycleClock::calibration_loop() {
    // Background thread recalibrates every 60s for NTP drift
    while (running_.load(std::memory_order_relaxed)) {
        // Sleep 60s in 1s chunks so stop() exits quickly
        for (int i = 0; i < 60 && running_.load(std::memory_order_relaxed); ++i) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        if (!running_.load(std::memory_order_relaxed)) break;
        
        // Recalibrate to sync with system clock (NTP-adjusted)
        uint64_t cycles_start = rdtsc();
        uint64_t time_start = system_time_ns();
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        uint64_t cycles_end = rdtsc();
        uint64_t time_end = system_time_ns();
        
        uint64_t delta_cycles = cycles_end - cycles_start;
        uint64_t delta_ns = time_end - time_start;
        
        if (delta_cycles > 0 && delta_ns > 0) {
            double new_ratio = static_cast<double>(delta_ns) / static_cast<double>(delta_cycles);
            double old_ratio = ns_per_cycle_.load(std::memory_order_relaxed);
            
            // Only update if change is significant (>0.1%)
            if (std::abs(new_ratio - old_ratio) / old_ratio > 0.001) {
                ns_per_cycle_.store(new_ratio, std::memory_order_release);
                fmt::print("[CycleClock] NTP recalibration: {:.6f} ns/cycle\n", new_ratio);
            }
        }
    }
}

void CycleClock::start() {
    if (running_.load(std::memory_order_relaxed)) {
        return;  // Already started
    }
    
    // Initial calibration
    calibrate();
    
    // Start background NTP sync thread
    running_.store(true, std::memory_order_release);
    calibration_thread_ = std::thread(&CycleClock::calibration_loop, this);
    
    fmt::print("[CycleClock] Started with NTP background sync\n");
}

void CycleClock::stop() {
    running_.store(false, std::memory_order_release);
    if (calibration_thread_.joinable()) {
        calibration_thread_.join();
    }
}

} // namespace market_system