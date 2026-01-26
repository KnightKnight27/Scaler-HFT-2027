#include <iostream>
#include <chrono>
#include <thread>
#include <pthread.h>
#include <sched.h>
#include <fmt/core.h>
#include <fmt/chrono.h>
#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shm_utils.hpp"

const std::string SHM_NAME = "/market_data_shm";
const size_t SHM_SIZE = sizeof(RingBuffer<1024>);

void set_cpu_affinity(int cpu_id) {
#ifdef __linux__
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);
    pthread_t current_thread = pthread_self();
    pthread_setaffinity_np(current_thread, sizeof(cpu_set_t), &cpuset);
    fmt::print("Pinned thread to CPU {}\n", cpu_id);
#endif
}

int main() {
    try {
        set_cpu_affinity(2); // Pin consumer to core 2
        fmt::print("SHM Consumer started. Waiting for shared memory...\n");
        
        void* ptr = nullptr;
        while (!ptr) {
            try {
                ptr = get_shm(SHM_NAME, SHM_SIZE);
            } catch (...) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }

        RingBuffer<1024>* rb = static_cast<RingBuffer<1024>*>(ptr);
        fmt::print("Connected to Shared Memory.\n");

        while (true) {
            MarketData data;
            if (rb->pop(data)) {
                auto now = std::chrono::high_resolution_clock::now();
                auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
                
                fmt::print("[SHM] [{}] {} BID={:.2f} ASK={:.2f} (Latency: {} ns)\n",
                           now_ns, data.instrument, data.bid, data.ask, now_ns - data.timestamp_ns);
            } else {
                // Busy wait or small sleep for ultra-low latency
                // In a real HFT system, we might use CPU yields or just busy loop
                std::this_thread::sleep_for(std::chrono::microseconds(1));
            }
        }
    } catch (const std::exception& e) {
        fmt::print("Error: {}\n", e.what());
    }
    return 0;
}
