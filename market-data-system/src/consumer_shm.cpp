#include "common.hpp"
#include "shm_wrapper.hpp"
#include <fmt/core.h>
#include <thread>
#include <chrono>
#include <iostream>

int main() {
    try {
        fmt::print("Attempting to connect to Shared Memory...\n");
        
        // Retry logic for startup (publisher might take a moment)
        std::unique_ptr<ShmWrapper> shm;
        for (int i = 0; i < 10; i++) {
            try {
                shm = std::make_unique<ShmWrapper>(SHM_NAME, SHM_SIZE, false);
                break;
            } catch (...) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                if (i == 9) throw;
            }
        }

        RingBuffer* rb = static_cast<RingBuffer*>(shm->get_address());
        fmt::print("Connected to Shared Memory. Listening...\n");

        while (true) {
            size_t curr_read = rb->read_idx.load(std::memory_order_relaxed);
            size_t curr_write = rb->write_idx.load(std::memory_order_acquire);
            
            if (curr_read < curr_write) {
                // Read data
                const Message& msg = rb->buffer[curr_read % RING_BUFFER_SIZE];
                
                // We copy it out before advancing read_idx? Or just use it?
                // Copy is safer in case we want to do heavy IO. 
                Message m = msg;

                // Advance read index
                rb->read_idx.store(curr_read + 1, std::memory_order_release);
                
                // Log
                fmt::print("[{}] {} BID={:.2f} ASK={:.2f}\n", 
                    m.timestamp_ns, m.instrument, m.bid, m.ask);
            } else {
                // Spin-wait (low latency)
                // Using built-in pause instruction if available could be better: _mm_pause();
                // For portable C++, yield is okay.
                std::this_thread::yield(); 
            }
        }
    } catch (const std::exception& e) {
        fmt::print(stderr, "Consumer SHM Error: {}. Ensure 'publisher' is running.\n", e.what());
    }
    return 0;
}
