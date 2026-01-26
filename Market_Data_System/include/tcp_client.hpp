#pragma once

#include <string>
#include <functional>
#include <boost/asio.hpp>
#include <fmt/core.h>
#include <nlohmann/json.hpp>
#include "market_data.hpp"

namespace mds {

using boost::asio::ip::tcp;

class TcpClient {
public:
    using MessageHandler = std::function<void(const MarketData&)>;

    TcpClient(boost::asio::io_context& io_context, 
              const std::string& host, 
              uint16_t port,
              MessageHandler handler)
        : io_context_(io_context)
        , socket_(io_context)
        , handler_(std::move(handler)) {
        
        tcp::resolver resolver(io_context);
        auto endpoints = resolver.resolve(host, std::to_string(port));
        
        boost::asio::async_connect(
            socket_, endpoints,
            [this](boost::system::error_code ec, const tcp::endpoint& endpoint) {
                if (!ec) {
                    fmt::print("[TCP Client] Connected to {}:{}\n",
                        endpoint.address().to_string(), endpoint.port());
                    start_read();
                } else {
                    fmt::print("[TCP Client] Connection failed: {}\n", ec.message());
                }
            }
        );
    }

    void close() {
        if (socket_.is_open()) {
            boost::system::error_code ec;
            socket_.close(ec);
        }
    }

private:
    void start_read() {
        boost::asio::async_read_until(
            socket_,
            buffer_,
            '\n',
            [this](boost::system::error_code ec, std::size_t bytes_transferred) {
                if (!ec) {
                    std::istream is(&buffer_);
                    std::string line;
                    std::getline(is, line);
                    
                    try {
                        auto json = nlohmann::json::parse(line);
                        MarketData data = MarketData::from_json(json);
                        handler_(data);
                    } catch (const std::exception& e) {
                        fmt::print("[TCP Client] JSON parse error: {}\n", e.what());
                    }
                    
                    start_read();
                } else if (ec != boost::asio::error::eof) {
                    fmt::print("[TCP Client] Read error: {}\n", ec.message());
                }
            }
        );
    }

    boost::asio::io_context& io_context_;
    tcp::socket socket_;
    boost::asio::streambuf buffer_;
    MessageHandler handler_;
};

} // namespace mds
