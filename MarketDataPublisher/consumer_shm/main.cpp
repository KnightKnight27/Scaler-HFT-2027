#include <iostream>
#include <thread>
#include <chrono>
#include <fmt/chrono.h>
#include <fmt/format.h>
#include "message.h"
#include "ring_buffer.h"
#include "cpu_utils.h"

int main() {
    // Pin Process B to Core 1
    pin_thread(1);
    
    try {
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        fmt::print("Starting SHM Consumer...\n");
        ShmReader reader;
        
        while (true) {
            MarketMessage msg;
            if (reader.read(msg)) {
                auto now = std::chrono::system_clock::now();
                fmt::print("[{:%H:%M:%S}] {} BID={:.2f} ASK={:.2f}\n", 
                           now, msg.instrument, msg.bid, msg.ask);
            } else {
                std::this_thread::yield();
            }
        }
    } catch (const std::exception& e) {
        fmt::print(stderr, "Consumer SHM Error: {}\n", e.what());
    }
    return 0;
}
