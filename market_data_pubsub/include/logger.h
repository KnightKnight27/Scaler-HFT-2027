#pragma once

#include <fmt/core.h>
#include <fstream>
#include <string>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <sys/stat.h>
#include <sys/types.h>
#include <memory>

class Logger {
public:
    Logger(const std::string& role) {
        // Create logs directory if it doesn't exist
        ensure_logs_directory();
        
        // Generate timestamped filename
        std::string filename = generate_log_filename(role);
        log_file_path_ = "logs/" + filename;
        
        // Open log file
        log_file_ = std::make_unique<std::ofstream>(log_file_path_, std::ios::out);
        if (!log_file_->is_open()) {
            // Fallback to current directory if logs/ creation failed
            log_file_path_ = filename;
            log_file_ = std::make_unique<std::ofstream>(log_file_path_, std::ios::out);
        }
        
        if (log_file_->is_open()) {
            // Write header
            auto now = std::chrono::system_clock::now();
            auto time_t = std::chrono::system_clock::to_time_t(now);
            std::tm* tm_info = std::localtime(&time_t);
            
            std::string header = fmt::format("=== Market Data {} Log ===\n", role);
            std::string start_time_str = fmt::format("Started: {:04d}-{:02d}-{:02d} {:02d}:{:02d}:{:02d}\n\n",
                tm_info->tm_year + 1900, tm_info->tm_mon + 1, tm_info->tm_mday,
                tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec);
            
            *log_file_ << header << start_time_str;
            log_file_->flush();
        }
    }
    
    ~Logger() {
        if (log_file_ && log_file_->is_open()) {
            *log_file_ << "\n=== Log End ===\n";
            log_file_->flush();
            log_file_->close();
        }
    }
    
    // Log function that writes to both file and stdout using fmt
    template<typename... Args>
    void logf(const char* format, Args&&... args) {
        // Format the message
        std::string msg = fmt::format(format, std::forward<Args>(args)...);
        
        // Write to stdout using fmt
        fmt::print("{}", msg);
        std::fflush(stdout);
        
        // Write to file
        if (log_file_ && log_file_->is_open()) {
            *log_file_ << msg;
            log_file_->flush();
        }
    }
    
    // Overload for stderr
    template<typename... Args>
    void logf_error(const char* format, Args&&... args) {
        std::string msg = fmt::format(format, std::forward<Args>(args)...);
        
        // Write to stderr using fmt
        fmt::print(stderr, "{}", msg);
        std::fflush(stderr);
        
        // Write to file
        if (log_file_ && log_file_->is_open()) {
            *log_file_ << msg;
            log_file_->flush();
        }
    }
    
    const std::string& get_log_file_path() const {
        return log_file_path_;
    }
    
private:
    void ensure_logs_directory() {
        struct stat info;
        if (stat("logs", &info) != 0) {
            // Directory doesn't exist, try to create it
            #ifdef _WIN32
                _mkdir("logs");
            #else
                mkdir("logs", 0755);
            #endif
        }
    }
    
    std::string generate_log_filename(const std::string& role) {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        std::tm* tm_info = std::localtime(&time_t);
        
        std::ostringstream oss;
        oss << role << "-"
            << std::setfill('0') << std::setw(4) << (tm_info->tm_year + 1900)
            << std::setw(2) << (tm_info->tm_mon + 1)
            << std::setw(2) << tm_info->tm_mday << "-"
            << std::setw(2) << tm_info->tm_hour
            << std::setw(2) << tm_info->tm_min
            << std::setw(2) << tm_info->tm_sec << ".log";
        
        return oss.str();
    }
    
    std::unique_ptr<std::ofstream> log_file_;
    std::string log_file_path_;
};
