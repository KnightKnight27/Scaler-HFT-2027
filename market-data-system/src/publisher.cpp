#include "common.hpp"
#include "shm_wrapper.hpp"
#include <fmt/core.h>
#include <nlohmann/json.hpp>
#include <asio.hpp>
#include <thread>
#include <chrono>
#include <random>
#include <vector>
#include <memory>
#include <atomic>

using asio::ip::tcp;

int main() {
    try {
        // 1. Setup Shared Memory
        fmt::print("Initializing Shared Memory Publisher...\n");
        ShmWrapper shm(SHM_NAME, SHM_SIZE, true);
        RingBuffer* rb = static_cast<RingBuffer*>(shm.get_address());
        
        // Reset indices for fresh start
        rb->write_idx.store(0);
        rb->read_idx.store(0);

        // 2. Setup TCP Server
        fmt::print("Starting TCP Server on port 8080...\n");
        asio::io_context io_context;
        tcp::acceptor acceptor(io_context, tcp::endpoint(tcp::v4(), 8080));
        
        std::vector<std::shared_ptr<tcp::socket>> clients;
        
        std::function<void()> do_accept = [&]() {
            auto socket = std::make_shared<tcp::socket>(io_context);
            acceptor.async_accept(*socket, [&](std::error_code ec) {
                if (!ec) {
                    socket->set_option(tcp::no_delay(true)); // Disable Nagle
                    clients.push_back(socket);
                    fmt::print("Client connected! Total clients: {}\n", clients.size());
                }
                do_accept();
            });
        };
        do_accept();

        // Run IO in separate thread
        std::thread net_thread([&]() { io_context.run(); });

        // 3. Publisher Loop
        std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<double> price_dist(2800.0, 2900.0);
        
        fmt::print("Publisher running. Press Ctrl+C to stop.\n");

        size_t counter = 0;
        while (true) {
            // Generate Data
            double price = price_dist(rng);
            Message msg;
            std::strncpy(msg.instrument, "RELIANCE", 16);
            msg.instrument[15] = '\0';
            msg.bid = price;
            msg.ask = price + 0.05;
            msg.timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();

            // Prepare JSON
            nlohmann::json j;
            j["instrument"] = msg.instrument;
            j["bid"] = msg.bid;
            j["ask"] = msg.ask;
            j["timestamp_ns"] = msg.timestamp_ns; // Nanoseconds
            std::string json_str = j.dump() + "\n"; // Newline delimited for stream parsing

            // A. Push to Shared Memory
            size_t curr_write = rb->write_idx.load(std::memory_order_relaxed);
            size_t curr_read = rb->read_idx.load(std::memory_order_acquire);
            
            if (curr_write - curr_read < RING_BUFFER_SIZE) {
                rb->buffer[curr_write % RING_BUFFER_SIZE] = msg;
                rb->write_idx.store(curr_write + 1, std::memory_order_release);
            } else {
                 // Buffer full - optionally log or block. We iterate to keep fresh data flowing.
            }

            // B. Push to TCP Clients
            // We use post to execute safely in the IO thread
            asio::post(io_context, [json_str, &clients]() {
                auto data = std::make_shared<std::string>(json_str);
                for (auto it = clients.begin(); it != clients.end();) {
                    if ((*it)->is_open()) {
                        asio::async_write(**it, asio::buffer(*data), [data](std::error_code, std::size_t){});
                        ++it;
                    } else {
                        it = clients.erase(it);
                    }
                }
            });

            // Log every 100 messages to console
            if (counter++ % 100 == 0) {
                fmt::print("Published: {} clients connected. Last: {}\n", clients.size(), json_str);
            }

            // Simulate tick interval (e.g. 10ms for 100 msg/sec)
            std::this_thread::sleep_for(std::chrono::milliseconds(10)); 
        }

        if (net_thread.joinable()) net_thread.join();

    } catch (const std::exception& e) {
        fmt::print(stderr, "Publisher Error: {}\n", e.what());
    }
    return 0;
}
