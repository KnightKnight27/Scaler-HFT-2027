#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <fstream>
#include <fmt/format.h>
#include "tsc_clock.h"
#include <sstream>


class Logger {
private:
    void flush_loop();
    std::ofstream _file;
    std::vector<std::string> _batch;
    size_t _batch_size;
    size_t _flush_interval_ms;
    std::mutex _mutex;
    std::condition_variable _cv;
    bool _stop_flag = false;
    std::thread _flush_thread;

public:
    Logger(const std::string& filename = "hft.log", size_t batch_size = 256, size_t flush_interval_ms = 2000);
    ~Logger();

    void log(std::string msg);
    static Logger& instance();

};

enum class LogLevel {
    Info,
    Error
};

inline std::string log_level_to_string(LogLevel level) {
    switch (level) {
        case LogLevel::Info: return "INFO";
        case LogLevel::Error: return "ERROR";
        default: return "UNKNOWN";
    }
}

inline void log_message(LogLevel level, const std::string& msg) {
    std::ostringstream oss;
    oss << log_level_to_string(level) << " " << msg;
    Logger::instance().log(oss.str());
}

#define HFT_LOG_INFO(...)  log_message(LogLevel::Info, fmt::format(__VA_ARGS__))
#define HFT_LOG_ERROR(...) log_message(LogLevel::Error, fmt::format(__VA_ARGS__))
