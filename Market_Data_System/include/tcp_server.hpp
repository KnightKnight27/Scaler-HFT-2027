#pragma once

#include <boost/asio.hpp>
#include <memory>
#include <vector>
#include <mutex>
#include <string>

namespace mds {

using boost::asio::ip::tcp;

class TcpSession : public std::enable_shared_from_this<TcpSession> {
public:
    TcpSession(tcp::socket socket) : socket_(std::move(socket)) {}

    tcp::socket& socket() { return socket_; }

    void send(const std::string& message) {
        auto self = shared_from_this();
        boost::asio::async_write(
            socket_,
            boost::asio::buffer(message),
            [self](boost::system::error_code ec, std::size_t) {
                if (ec) {
                    self->socket_.close();
                }
            });
    }

    bool is_open() const { return socket_.is_open(); }

private:
    tcp::socket socket_;
};

class TcpServer {
public:
    TcpServer(boost::asio::io_context& io_context, uint16_t port)
        : acceptor_(io_context, tcp::endpoint(tcp::v4(), port)) {
        start_accept();
    }

    void broadcast(const std::string& message) {
        std::lock_guard<std::mutex> lock(sessions_mutex_);
        sessions_.erase(
            std::remove_if(sessions_.begin(), sessions_.end(),
                [](const std::shared_ptr<TcpSession>& s) { return !s->is_open(); }),
            sessions_.end());

        for (auto& session : sessions_) {
            session->send(message);
        }
    }

    size_t client_count() {
        std::lock_guard<std::mutex> lock(sessions_mutex_);
        return sessions_.size();
    }

private:
    void start_accept() {
        acceptor_.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    auto session = std::make_shared<TcpSession>(std::move(socket));
                    {
                        std::lock_guard<std::mutex> lock(sessions_mutex_);
                        sessions_.push_back(session);
                    }
                }
                start_accept();
            });
    }

    tcp::acceptor acceptor_;
    std::vector<std::shared_ptr<TcpSession>> sessions_;
    std::mutex sessions_mutex_;
};

}