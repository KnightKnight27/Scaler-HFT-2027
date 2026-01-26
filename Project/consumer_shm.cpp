#include <iostream>
#include <thread>
#include <chrono>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <fmt/core.h>
#include <cstring>
#include "ring_buffer.h"

int main() {
    const char* shm_name = "/market_shm";
    size_t shm_size = sizeof(RingBuffer);
    int shm_fd = shm_open(shm_name, O_RDWR, 0666);
    if (shm_fd == -1) {
        perror("shm_open");
        return 1;
    }
    void* ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    RingBuffer* ring = static_cast<RingBuffer*>(ptr);
    while (true) {
        Message msg;
        if (ring->pop(msg)) {
            auto tp = std::chrono::system_clock::time_point{std::chrono::nanoseconds{msg.timestamp_ns}};
            auto time_t = std::chrono::system_clock::to_time_t(tp);
            std::tm tm = *std::localtime(&time_t);
            auto ns_part = msg.timestamp_ns % 1000000000ULL;
            fmt::print("[{:02d}:{:02d}:{:02d}.{}] {} BID={} ASK={}\n", tm.tm_hour, tm.tm_min, tm.tm_sec, ns_part, msg.instrument, msg.bid, msg.ask);
        } else {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    }
    return 0;
}