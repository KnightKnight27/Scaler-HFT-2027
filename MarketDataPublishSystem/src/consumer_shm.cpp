#include "message.h"
#include "ring_buffer.h"
#include "shm_manager.h"
#include "utils.h"
#include <thread>

int main() {
    try {
        RingBuffer* ring = nullptr;
        
        // Retry logic handled cleanly here
        while ((ring = ShmManager::get_shm(false)) == nullptr) {
            fmt::print("Waiting for Publisher...\n");
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        fmt::print("SHM Consumer attached. Listening...\n");

        while (true) {
            size_t curr_read = ring->read_idx.load(std::memory_order_relaxed);
            
            if (curr_read == ring->write_idx.load(std::memory_order_acquire)) {
                std::this_thread::yield(); 
                continue;
            }

            MarketMessage msg = ring->buffer[curr_read];
            ring->read_idx.store((curr_read + 1) % RING_BUFFER_SIZE, std::memory_order_release);

            fmt::print("[{}] SHM MSG: {} BID={:.2f} ASK={:.2f} LATENCY={}ns\n", 
                get_time_str(), msg.instrument, msg.bid, msg.ask, 
                now_ns() - msg.timestamp_ns);
        }
    } catch (const std::exception& e) {
        fmt::print(stderr, "Error: {}\n", e.what());
    }
    return 0;
}