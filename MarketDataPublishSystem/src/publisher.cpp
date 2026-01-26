#include "message.h"
#include "ring_buffer.h"
#include "shm_manager.h"
#include "tcp_utils.h"
#include "utils.h"

#include <iostream>
#include <thread>
#include <cstring>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int main() {
    try {
        RingBuffer* ring = ShmManager::get_shm(true);
        int server_fd = create_tcp_server();
        
        fmt::print("Publisher waiting for TCP connection on port {}...\n", PORT);
        int sock = accept(server_fd, nullptr, nullptr);
        if (sock < 0) throw std::runtime_error("Accept failed");
        
        optimize_socket(sock);

        fmt::print("Publisher started. Sending data...\n");

        double base_price = 2850.0;
        
        while (true) {
            // 1. Prepare Data
            MarketMessage msg;
            std::strncpy(msg.instrument, "RELIANCE", 16);
            msg.bid = base_price + (rand() % 100) / 100.0;
            msg.ask = msg.bid + 0.05;
            msg.timestamp_ns = now_ns();

            size_t curr_write = ring->write_idx.load(std::memory_order_relaxed);
            size_t next_write = (curr_write + 1) % RING_BUFFER_SIZE;
            
            if (next_write != ring->read_idx.load(std::memory_order_acquire)) {
                ring->buffer[curr_write] = msg;
                ring->write_idx.store(next_write, std::memory_order_release);
            }

            json j;
            j["instrument"] = msg.instrument;
            j["bid"] = msg.bid;
            j["ask"] = msg.ask;
            j["timestamp_ns"] = msg.timestamp_ns;
            
            std::string s = j.dump() + "\n"; 
            send(sock, s.c_str(), s.length(), 0);

            std::this_thread::sleep_for(std::chrono::milliseconds(500)); 
            base_price += ((rand() % 3) - 1) * 0.1;
        }

    } catch (const std::exception& e) {
        fmt::print(stderr, "Error: {}\n", e.what());
    }
    return 0;
}