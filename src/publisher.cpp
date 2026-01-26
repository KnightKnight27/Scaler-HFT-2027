#include <iostream>
#include <chrono>
#include <thread>
#include <boost/asio.hpp>
#include <nlohmann/json.hpp>
#include <fmt/core.h>
#include <fmt/chrono.h>
#include <cstring>
#include <pthread.h>
#include <sched.h>
#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shm_utils.hpp"

using boost::asio::ip::tcp;
using json = nlohmann::json;

const std::string SHM_NAME = "/market_data_shm";
const size_t SHM_SIZE = sizeof(RingBuffer<1024>);

void generate_market_data(MarketData& data) {
    static double price = 2850.25;
    price += (rand() % 100 - 50) / 100.0;
    
    std::strncpy(data.instrument, "RELIANCE", 16);
    data.bid = price;
    data.ask = price + 0.50;
    data.timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::high_resolution_clock::now().time_since_epoch()
    ).count();
}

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
        set_cpu_affinity(1); // Pin publisher to core 1

        // Setup Shared Memory
        unlink_shm(SHM_NAME);
        void* ptr = create_shm(SHM_NAME, SHM_SIZE);
        RingBuffer<1024>* rb = new (ptr) RingBuffer<1024>();

        // Setup TCP Server
        boost::asio::io_context io_context;
        tcp::acceptor acceptor(io_context, tcp::endpoint(tcp::v4(), 9000));
        fmt::print("Publisher started. Waiting for TCP consumer...\n");

        tcp::socket socket(io_context);
        acceptor.accept(socket);
        socket.set_option(tcp::no_delay(true));
        fmt::print("TCP Consumer connected.\n");

        while (true) {
            MarketData data;
            generate_market_data(data);

            // 1. Write to SHM
            if (!rb->push(data)) {
                // fmt::print("SHM Buffer full\n");
            }

            // 2. Write to TCP
            json j;
            j["instrument"] = data.instrument;
            j["bid"] = data.bid;
            j["ask"] = data.ask;
            j["timestamp_ns"] = data.timestamp_ns;
            
            std::string msg = j.dump() + "\n";
            boost::system::error_code ec;
            boost::asio::write(socket, boost::asio::buffer(msg), ec);
            
            if (ec) {
                fmt::print("TCP send failed: {}\n", ec.message());
                break;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Simulate 10Hz updates
        }

        unlink_shm(SHM_NAME);
    } catch (const std::exception& e) {
        fmt::print("Error: {}\n", e.what());
    }
    return 0;
}
