/**
 * Logger Utility with Colored Console Output and File Logging
 * 
 * Features:
 * - Colored console output using fmt::color
 * - Automatic file logging to separate directories
 * - Thread-safe logging
 */

#pragma once

#include <fstream>
#include <string>
#include <mutex>
#include <filesystem>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

#include <fmt/core.h>
#include <fmt/color.h>
#include <fmt/chrono.h>

namespace mds {

// Color definitions for different log levels
namespace colors {
    constexpr auto INFO = fmt::color::cyan;
    constexpr auto SUCCESS = fmt::color::green;
    constexpr auto WARNING = fmt::color::yellow;
    constexpr auto ERROR = fmt::color::red;
    constexpr auto DATA = fmt::color::white;
    constexpr auto HEADER = fmt::color::magenta;
    constexpr auto STATS = fmt::color::light_blue;
    constexpr auto TIMESTAMP = fmt::color::gray;
}

/**
 * Logger class that writes to both console (with colors) and file
 */
class Logger {
private:
    std::ofstream file_;
    std::mutex mutex_;
    bool file_enabled_ = false;
    std::string log_dir_;

    static std::string get_timestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        std::tm* tm = std::localtime(&time);
        std::ostringstream oss;
        oss << std::put_time(tm, "%Y-%m-%d_%H-%M-%S") << "_" << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }

public:
    Logger() = default;

    /**
     * Initialize the logger with a log directory
     * @param component_name Name of the component (publisher, shm_consumer, tcp_consumer)
     * @param base_dir Base directory for logs (defaults to "logs")
     */
    bool init(const std::string& component_name, const std::string& base_dir = "logs") {
        try {
            // Create log directory: logs/<component_name>/
            log_dir_ = base_dir + "/" + component_name;
            std::filesystem::create_directories(log_dir_);
            
            // Create log file with timestamp
            std::string filename = log_dir_ + "/" + component_name + "_" + get_timestamp() + ".log";
            file_.open(filename, std::ios::out | std::ios::app);
            
            if (file_.is_open()) {
                file_enabled_ = true;
                fmt::print(fmt::fg(colors::SUCCESS), "[INFO] Log file: {}\n", filename);
                file_ << "=== Log started at " << get_timestamp() << " ===" << std::endl;
                return true;
            }
        } catch (const std::exception& e) {
            fmt::print(fmt::fg(colors::WARNING), "[WARN] Failed to create log file: {}\n", e.what());
        }
        return false;
    }

    ~Logger() {
        if (file_.is_open()) {
            file_ << "=== Log ended ===" << std::endl;
            file_.close();
        }
    }

    // Write to file only (for raw data)
    void log_file(const std::string& msg) {
        if (!file_enabled_) return;
        std::lock_guard<std::mutex> lock(mutex_);
        file_ << msg;
        file_.flush();
    }

    // Header messages (magenta)
    template<typename... Args>
    void header(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print(fmt::fg(colors::HEADER) | fmt::emphasis::bold, "{}", msg);
        log_file(msg);
    }

    // Info messages (cyan)
    template<typename... Args>
    void info(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print(fmt::fg(colors::INFO), "{}", msg);
        log_file(msg);
    }

    // Success messages (green)
    template<typename... Args>
    void success(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print(fmt::fg(colors::SUCCESS), "{}", msg);
        log_file(msg);
    }

    // Warning messages (yellow)
    template<typename... Args>
    void warn(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print(fmt::fg(colors::WARNING), "{}", msg);
        log_file(msg);
    }

    // Error messages (red)
    template<typename... Args>
    void error(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print(fmt::fg(colors::ERROR), "{}", msg);
        log_file(msg);
    }

    // Data/normal messages (white)
    template<typename... Args>
    void data(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print(fmt::fg(colors::DATA), "{}", msg);
        log_file(msg);
    }

    // Stats messages (light blue)
    template<typename... Args>
    void stats(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print(fmt::fg(colors::STATS), "{}", msg);
        log_file(msg);
    }

    // Plain print (no color, white text)
    template<typename... Args>
    void print(fmt::format_string<Args...> fmt_str, Args&&... args) {
        auto msg = fmt::format(fmt_str, std::forward<Args>(args)...);
        fmt::print("{}", msg);
        log_file(msg);
    }
};

} // namespace mds
