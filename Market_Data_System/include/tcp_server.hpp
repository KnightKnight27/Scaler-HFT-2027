#pragma once

#include <memory>
#include <vector>
#include <string>
#include <functional>
#include <boost/asio.hpp>
#include <fmt/core.h>
#include "market_data.hpp"

namespace mds {

using boost::asio::ip::tcp;

class TcpSession : public std::enable_shared_from_this<TcpSession> {
public:
    explicit TcpSession(tcp::socket socket)
        : socket_(std::move(socket)) {}

    void start() {
        // Session started, ready to send data
    }

    void send(const std::string& message) {
        auto self = shared_from_this();
        auto msg = std::make_shared<std::string>(message + "\n");
        
        boost::asio::async_write(
            socket_,
            boost::asio::buffer(*msg),
            [self, msg](boost::system::error_code ec, std::size_t /*length*/) {
                if (ec) {
                    // Client disconnected or error
                    self->close();
                }
            }
        );
    }

    bool is_open() const { return socket_.is_open(); }
    
    void close() {
        if (socket_.is_open()) {
            boost::system::error_code ec;
            socket_.close(ec);
        }
    }

private:
    tcp::socket socket_;
};

class TcpServer {
public:
    TcpServer(boost::asio::io_context& io_context, uint16_t port)
        : acceptor_(io_context, tcp::endpoint(tcp::v4(), port))
        , io_context_(io_context) {
        start_accept();
    }

    // Broadcast message to all connected clients
    void broadcast(const MarketData& data) {
        std::string json_msg = data.to_json().dump();
        
        // Remove disconnected clients
        sessions_.erase(
            std::remove_if(sessions_.begin(), sessions_.end(),
                [](const std::shared_ptr<TcpSession>& s) { return !s->is_open(); }),
            sessions_.end()
        );

        // Send to all connected clients
        for (auto& session : sessions_) {
            session->send(json_msg);
        }
    }

    size_t client_count() const { return sessions_.size(); }

private:
    void start_accept() {
        acceptor_.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    fmt::print("[TCP] New client connected from {}:{}\n",
                        socket.remote_endpoint().address().to_string(),
                        socket.remote_endpoint().port());
                    
                    auto session = std::make_shared<TcpSession>(std::move(socket));
                    session->start();
                    sessions_.push_back(session);
                }
                start_accept();
            }
        );
    }

    tcp::acceptor acceptor_;
    boost::asio::io_context& io_context_;
    std::vector<std::shared_ptr<TcpSession>> sessions_;
};

} // namespace mds
