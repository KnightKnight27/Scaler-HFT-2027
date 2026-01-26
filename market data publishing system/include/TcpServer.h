#pragma once
#include <boost/asio.hpp>
#include <vector>
#include <memory>
#include "TcpSession.h"

class TcpServer {
public:
    TcpServer(boost::asio::io_context& io, uint16_t port)
        : acceptor_(io, boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), port)) {
        accept();
    }

    void broadcast(const char* data, size_t len) {
        for (auto& s : sessions_) s->enqueue(data, len);
    }

private:
    void accept() {
        acceptor_.async_accept([this](auto ec, boost::asio::ip::tcp::socket sock) {
            if (!ec) {
                auto session = std::make_shared<TcpSession>(std::move(sock));
                sessions_.push_back(session);
                session->start();
            }
            accept();
        });
    }

    boost::asio::ip::tcp::acceptor acceptor_;
    std::vector<std::shared_ptr<TcpSession>> sessions_;
};
