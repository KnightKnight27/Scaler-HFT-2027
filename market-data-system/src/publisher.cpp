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
#include <deque>

using asio::ip::tcp;

class ClientSession : public std::enable_shared_from_this<ClientSession> {
public:
    ClientSession(tcp::socket socket) : socket_(std::move(socket)) {}

    void send(const std::string& msg) {
        bool write_in_progress = !write_queue_.empty();
        write_queue_.push_back(msg);
        if (!write_in_progress) {
            do_write();
        }
    }

    tcp::socket& socket() { return socket_; }
    bool is_open() { return socket_.is_open(); }

private:
    void do_write() {
        auto self(shared_from_this());
        asio::async_write(socket_, asio::buffer(write_queue_.front()),
            [this, self](std::error_code ec, std::size_t /*length*/) {
                if (!ec) {
                    write_queue_.pop_front();
                    if (!write_queue_.empty()) {
                        do_write();
                    }
                } else {
                    // Log error and close?
                    // socket_.close(); // managed by main loop cleanup or destructor
                }
            });
    }

    tcp::socket socket_;
    std::deque<std::string> write_queue_;
};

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
        
        std::vector<std::shared_ptr<ClientSession>> clients;
        
        std::function<void()> do_accept = [&]() {
            acceptor.async_accept([&](std::error_code ec, tcp::socket socket) {
                if (!ec) {
                    socket.set_option(tcp::no_delay(true)); // Disable Nagle
                    clients.push_back(std::make_shared<ClientSession>(std::move(socket)));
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
            j["timestamp_ns"] = msg.timestamp_ns; 
            std::string json_str = j.dump() + "\n"; 

            // A. Push to Shared Memory
            size_t curr_write = rb->write_idx.load(std::memory_order_relaxed);
            size_t curr_read = rb->read_idx.load(std::memory_order_acquire);
            
            if (curr_write - curr_read < RING_BUFFER_SIZE) {
                rb->buffer[curr_write % RING_BUFFER_SIZE] = msg;
                rb->write_idx.store(curr_write + 1, std::memory_order_release);
            }

            // B. Push to TCP Clients
            // We use post to execute safely in the IO thread
            asio::post(io_context, [json_str, &clients]() {
                for (auto it = clients.begin(); it != clients.end();) {
                    if ((*it)->is_open()) {
                        (*it)->send(json_str);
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
