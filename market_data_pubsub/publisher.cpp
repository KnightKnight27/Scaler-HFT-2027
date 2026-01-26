#include "include/message.h"
#include "include/shm_ring_buffer.h"
#include "include/logger.h"
#include <boost/asio.hpp>
#include <fmt/core.h>
#include <fmt/chrono.h>
#include <memory>
#include <thread>
#include <random>
#include <chrono>
#include <vector>
#include <mutex>
#include <cmath>
#include <sys/socket.h>
#include <netinet/tcp.h>

using boost::asio::ip::tcp;

class TCPSession : public std::enable_shared_from_this<TCPSession> {
public:
    TCPSession(tcp::socket socket) : socket_(std::move(socket)) {
        // Disable Nagle's algorithm for low latency
        tcp::no_delay option(true);
        socket_.set_option(option);
        
        // Set socket buffer sizes for better performance
        boost::asio::socket_base::send_buffer_size send_buf_size(64 * 1024);
        boost::asio::socket_base::receive_buffer_size recv_buf_size(64 * 1024);
        socket_.set_option(send_buf_size);
        socket_.set_option(recv_buf_size);
    }
    
    void start() {
        // Just keep the connection alive, publisher will write
    }
    
    void send_message(const std::string& json_msg) {
        auto self = shared_from_this();
        std::string msg_with_newline = json_msg + "\n";
        boost::asio::async_write(
            socket_,
            boost::asio::buffer(msg_with_newline),
            [this, self](boost::system::error_code ec, std::size_t /*length*/) {
                if (ec) {
                    // Connection closed or error - silently handle
                }
            }
        );
    }
    
    tcp::socket& socket() { return socket_; }
    
private:
    tcp::socket socket_;
};

class TCPServer {
public:
    TCPServer(boost::asio::io_context& io, short port, Logger* logger)
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)), logger_(logger) {
        accept();
    }
    
    void broadcast_message(const std::string& json_msg) {
        std::lock_guard<std::mutex> lock(sessions_mutex_);
        // Send to all connected clients
        auto it = sessions_.begin();
        while (it != sessions_.end()) {
            if (*it) {
                (*it)->send_message(json_msg);
                ++it;
            } else {
                it = sessions_.erase(it);
            }
        }
    }
    
private:
    void accept() {
        acceptor_.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    auto session = std::make_shared<TCPSession>(std::move(socket));
                    {
                        std::lock_guard<std::mutex> lock(sessions_mutex_);
                        sessions_.push_back(session);
                        if (logger_) {
                            logger_->logf("New TCP client connected (total: {})\n", sessions_.size());
                        }
                    }
                    session->start();
                }
                accept();  // Keep accepting new clients
            }
        );
    }
    
    tcp::acceptor acceptor_;
    std::vector<std::shared_ptr<TCPSession>> sessions_;
    std::mutex sessions_mutex_;
    Logger* logger_;
};

// Generate realistic market data
class MarketDataGenerator {
public:
    MarketDataGenerator() : gen_(std::random_device{}()), price_dist_(2800.0, 3000.0) {
        instruments_ = {"RELIANCE", "TCS", "INFY", "HDFCBANK", "ICICIBANK", 
                        "HINDUNILVR", "BHARTIARTL", "SBIN", "BAJFINANCE", "KOTAKBANK"};
    }
    
    Message generate() {
        std::string instrument = instruments_[gen_() % instruments_.size()];
        
        // Generate realistic bid/ask spread
        double mid_price = price_dist_(gen_);
        double spread = 0.5 + (gen_() % 100) / 100.0;  // Spread between 0.5 and 1.5
        double bid = mid_price - spread / 2.0;
        double ask = mid_price + spread / 2.0;
        
        // Round to 2 decimal places
        bid = std::round(bid * 100.0) / 100.0;
        ask = std::round(ask * 100.0) / 100.0;
        
        int64_t timestamp_ns = get_timestamp_ns();
        
        return Message(instrument, bid, ask, timestamp_ns);
    }
    
private:
    std::mt19937 gen_;
    std::uniform_real_distribution<double> price_dist_;
    std::vector<std::string> instruments_;
};

int main(int argc, char* argv[]) {
    Logger logger("publisher");
    
    try {
        // Parse command line arguments
        short port = 9000;
        int rate_hz = 100;  // Messages per second
        
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            if (arg == "--port" && i + 1 < argc) {
                port = std::stoi(argv[++i]);
            } else if (arg == "--rate" && i + 1 < argc) {
                rate_hz = std::stoi(argv[++i]);
            }
        }
        
        logger.logf("Starting Market Data Publisher\n");
        logger.logf("  Port: {}\n", port);
        logger.logf("  Rate: {} msg/s\n", rate_hz);
        logger.logf("  Log file: {}\n", logger.get_log_file_path());
        
        // Initialize shared memory
        const std::string shm_name = "/market_data_shm";
        SharedMemoryManager shm_manager(shm_name, true);
        RingBuffer* ring_buffer = shm_manager.get_ring_buffer();
        
        // Initialize TCP server
        boost::asio::io_context io;
        TCPServer tcp_server(io, port, &logger);
        
        // Run IO context in separate thread
        std::thread io_thread([&io]() {
            io.run();
        });
        
        // Generate and publish market data
        MarketDataGenerator generator;
        auto interval = std::chrono::nanoseconds(1'000'000'000 / rate_hz);
        
        logger.logf("Publishing market data...\n");
        
        while (true) {
            auto start_time = std::chrono::steady_clock::now();
            
            // Generate message
            Message msg = generator.generate();
            std::string json_msg = msg.to_json();
            
            // Publish to shared memory
            while (!ring_buffer->push(msg)) {
                // Buffer full - wait a bit and retry
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            }
            
            // Publish to TCP
            tcp_server.broadcast_message(json_msg);
            
            // Rate limiting
            auto elapsed = std::chrono::steady_clock::now() - start_time;
            if (elapsed < interval) {
                std::this_thread::sleep_for(interval - elapsed);
            }
        }
        
    } catch (std::exception& e) {
        logger.logf_error("Error: {}\n", e.what());
        return 1;
    }
    
    return 0;
}
