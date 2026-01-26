#pragma once

#include <atomic>
#include <boost/asio.hpp>
#include "../common/market_data.h"
#include "../common/constants.h"

using boost::asio::ip::tcp;

/// TCP Consumer (Process C)
/// Consumes market data from TCP server
class TCPConsumer {
public:
    TCPConsumer();
    ~TCPConsumer();

    void start();
    void stop();

private:
    void connect_to_publisher();
    void read_loop();
    void handle_message(const std::string& json_line);

    // TCP components
    boost::asio::io_context io_context_;
    tcp::socket socket_;
    boost::asio::streambuf read_buffer_;

    // Control
    std::atomic<bool> running_{false};
    std::atomic<uint64_t> message_count_{0};

    // Statistics
    uint64_t total_latency_us_{0};
};
