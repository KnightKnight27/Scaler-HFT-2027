#include "logger.h"
#include <chrono>

Logger::Logger(const std::string& filename, size_t batch_size, size_t flush_interval_ms) : _file(filename, std::ios::app), _batch_size(batch_size), _flush_interval_ms(flush_interval_ms) {
    _flush_thread = std::thread([this] { flush_loop(); });
}

Logger::~Logger() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stop_flag = true;
        _cv.notify_all();
    }
    _flush_thread.join();
}

void Logger::log(std::string msg) {
    std::lock_guard<std::mutex> lock(_mutex);
    _batch.emplace_back(std::move(msg));
    if (_batch.size() >= _batch_size) {
        _cv.notify_one();
    }
}

void Logger::flush_loop() {
    while (true) {
        std::vector<std::string> to_write;
        {
            std::unique_lock<std::mutex> lock(_mutex);
            _cv.wait_for(lock, std::chrono::milliseconds(_flush_interval_ms), [this] {
                return _batch.size() >= _batch_size || _stop_flag;
            });
            if (_batch.empty() && _stop_flag) break;
            to_write.swap(_batch);
        }
        for (const auto& line : to_write) {
            _file << line << '\n';
        }
        _file.flush();
    }
}

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}
