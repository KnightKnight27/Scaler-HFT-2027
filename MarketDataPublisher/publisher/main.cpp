#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <random>
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <random>
#define ASIO_STANDALONE
#include <asio.hpp>
#include <fmt/format.h>
#include <nlohmann/json.hpp>
#include "message.h"
#include "ring_buffer.h"

#include "cpu_utils.h"

using asio::ip::tcp;


class MarketDataGenerator {
public:
    MarketDataGenerator(const std::string& instrument, double start_price)
        : instrument_(instrument), price_(start_price), gen_(std::random_device{}()), dist_(-0.5, 0.5) {}

    MarketMessage next() {
        price_ += dist_(gen_);
        if (price_ < 1.0) price_ = 1.0;

        MarketMessage msg;
        std::strncpy(msg.instrument, instrument_.c_str(), sizeof(msg.instrument) - 1);
        msg.instrument[sizeof(msg.instrument) - 1] = '\0';
        
        msg.bid = price_;
        msg.ask = price_ + 0.05;
        
        auto now = std::chrono::system_clock::now();
        msg.timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
        
        return msg;
    }

private:
    std::string instrument_;
    double price_;
    std::mt19937 gen_;
    std::uniform_real_distribution<> dist_;
};

// TCP Server to broadcast messages
class TcpServer {
public:
    TcpServer(asio::io_context& io_context, short port)
        : acceptor_(io_context, tcp::endpoint(tcp::v4(), port)) {
        accept();
    }

    void broadcast(const std::string& message) {
        // Remove disconnected clients
        clients_.erase(std::remove_if(clients_.begin(), clients_.end(),
            [](std::shared_ptr<tcp::socket>& socket) {
                return !socket->is_open(); 
            }), clients_.end());

        for (auto& socket : clients_) {
            auto msg_ptr = std::make_shared<std::string>(message + "\n");
            asio::async_write(*socket, asio::buffer(*msg_ptr),
                [msg_ptr](std::error_code ec, std::size_t /*length*/) {
                });
        }
    }

private:
    void accept() {
        auto socket = std::make_shared<tcp::socket>(acceptor_.get_executor());
        acceptor_.async_accept(*socket, [this, socket](std::error_code ec) {
            if (!ec) {
                // Set No Delay
                socket->set_option(tcp::no_delay(true));
                
                std::error_code op_ec;
                socket->set_option(asio::socket_base::send_buffer_size(65536), op_ec);
                


                clients_.push_back(socket);
                fmt::print("New TCP client connected\n");
            }
            accept();
        });
    }

    tcp::acceptor acceptor_;
    std::vector<std::shared_ptr<tcp::socket>> clients_;
};

int main() {
    // Pin process to Core 0 (Process A)
    pin_thread(0);

    // Disable buffering for logging
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    asio::io_context io_context;
    auto work_guard = asio::make_work_guard(io_context);
    
    std::thread io_thread;

    try {
        TcpServer server(io_context, 8080);

        // Run IO context in a separate thread
        io_thread = std::thread([&io_context]() { 
            io_context.run(); 
        });

        ShmWriter shm_writer;
        MarketDataGenerator generator("RELIANCE", 1387.0);

        fmt::print("Publisher started on TCP 8080 and SHM...\n");

        while (true) {
            MarketMessage msg = generator.next();
            
            // 1. Send via TCP
            std::string json_msg = to_json(msg);
            server.broadcast(json_msg);

            // 2. Write to SHM
            if (!shm_writer.write(msg)) {
                // Buffer full
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

    } catch (const std::exception& e) {
        fmt::print(stderr, "Publisher Error: {}\n", e.what());
    }

    // Cleanup
    io_context.stop();
    if (io_thread.joinable()) {
        io_thread.join();
    }

    return 0;
}
