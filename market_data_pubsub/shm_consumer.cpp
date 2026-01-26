#include "include/message.h"
#include "include/shm_ring_buffer.h"
#include "include/logger.h"
#include <fmt/core.h>
#include <chrono>
#include <thread>
#include <signal.h>

volatile bool running = true;

void signal_handler(int) {
    running = false;
}

int main(int argc, char* argv[]) {
    // Setup signal handler for graceful shutdown
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    bool verbose = false;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        }
    }
    
    Logger logger("shm_consumer");
    
    try {
        logger.logf("Starting Shared Memory Consumer\n");
        
        // Open shared memory
        const std::string shm_name = "/market_data_shm";
        SharedMemoryManager shm_manager(shm_name, false);
        RingBuffer* ring_buffer = shm_manager.get_ring_buffer();
        
        logger.logf("Connected to shared memory ring buffer\n");
        logger.logf("Waiting for messages...\n\n");
        logger.logf("  Log file: {}\n", logger.get_log_file_path());
        
        Message msg;
        size_t message_count = 0;
        auto start_time = std::chrono::steady_clock::now();
        
        while (running) {
            if (ring_buffer->pop(msg)) {
                message_count++;
                
                // Format timestamp for display
                auto now = std::chrono::system_clock::now();
                auto time_t = std::chrono::system_clock::to_time_t(now);
                auto duration = now.time_since_epoch();
                auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    duration - std::chrono::duration_cast<std::chrono::seconds>(duration)
                ).count();
                
                // Format: [HH:MM:SS.ns] INSTRUMENT BID=price ASK=price
                std::tm* tm_info = std::localtime(&time_t);
                logger.logf("[{:02d}:{:02d}:{:02d}.{:09d}] {} BID={:.2f} ASK={:.2f}\n",
                    tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec, nanos,
                    msg.instrument, msg.bid, msg.ask);
                
                if (verbose && message_count % 1000 == 0) {
                    auto elapsed = std::chrono::steady_clock::now() - start_time;
                    auto elapsed_sec = std::chrono::duration_cast<std::chrono::seconds>(elapsed).count();
                    if (elapsed_sec > 0) {
                        double msg_per_sec = static_cast<double>(message_count) / elapsed_sec;
                        logger.logf("  [Stats] Messages: {}, Rate: {:.2f} msg/s\n", 
                            message_count, msg_per_sec);
                    }
                }
            } else {
                // Buffer empty - yield CPU to avoid busy-wait
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            }
        }
        
        logger.logf("\nShutting down. Total messages received: {}\n", message_count);
        
    } catch (std::exception& e) {
        logger.logf_error("Error: {}\n", e.what());
        return 1;
    }
    
    return 0;
}
