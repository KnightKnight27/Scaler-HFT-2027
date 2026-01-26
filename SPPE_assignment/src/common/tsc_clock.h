#pragma once
#include <cstdint>
#include <chrono>
#include <thread>
#include <atomic>

class TscClock {
private:
    std::atomic<bool> shouldStopFlag_;
    uint64_t recalibrationIntervalMs_;
    std::thread backgroundThread_;
    uint64_t baseTimestampCounter_ = 0;
    uint64_t baseNanoseconds_ = 0;
    double nanosecondsPerCycle_ = 0.0;

    void recalibrateLoop() {
        while (!shouldStopFlag_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(recalibrationIntervalMs_));
            calibrate();
        }
    }

    void calibrate() {
        using namespace std::chrono;
        auto startTime = steady_clock::now();
        uint64_t startCycles = rdtscp();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        uint64_t endCycles = rdtscp();
        auto endTime = steady_clock::now();
        nanosecondsPerCycle_ = duration<double, std::nano>(endTime - startTime).count() / (endCycles - startCycles);
        baseTimestampCounter_ = endCycles;
        baseNanoseconds_ = duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count();
    }

public:
    explicit TscClock(uint64_t recalibrationIntervalMs = 10000) : shouldStopFlag_(false), recalibrationIntervalMs_(recalibrationIntervalMs) {
        calibrate();
        backgroundThread_ = std::thread([this]() { recalibrateLoop(); });
    }
    ~TscClock() {
        shouldStopFlag_.store(true);
        if (backgroundThread_.joinable()) backgroundThread_.join();
    }

    uint64_t nowNanoseconds() const noexcept {
        uint64_t currentCycles = rdtscp();
        return baseNanoseconds_ + static_cast<uint64_t>((currentCycles - baseTimestampCounter_) * nanosecondsPerCycle_);
    }

    static uint64_t rdtscp() noexcept {
#if defined(__x86_64__) || defined(_M_X64)
        unsigned int auxiliaryValue;
        return __builtin_ia32_rdtscp(&auxiliaryValue);
#elif defined(__aarch64__)
        uint64_t timestampCounter;
        asm volatile("mrs %0, cntvct_el0" : "=r"(timestampCounter));
        return timestampCounter;
#else
        // Fallback for other architectures
        return std::chrono::steady_clock::now().time_since_epoch().count();
#endif
    }

    static std::string formatNanoseconds(uint64_t nanoseconds) {
        time_t seconds = nanoseconds / 1000000000ULL;
        uint32_t remainingNanoseconds = nanoseconds % 1000000000ULL;
        struct tm timeValue;
        localtime_r(&seconds, &timeValue);
        char timeBuffer[32];
        std::snprintf(timeBuffer, sizeof(timeBuffer), "[%02d:%02d:%02d.%09u]",
            timeValue.tm_hour, timeValue.tm_min, timeValue.tm_sec, remainingNanoseconds);
        return std::string(timeBuffer);
    }
};
