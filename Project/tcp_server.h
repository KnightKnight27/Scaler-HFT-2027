#pragma once
#include <boost/asio.hpp>
#include <memory>
#include <string>
#include <chrono>
#include <cstring>
#include "message.h"
#include <fmt/core.h>
using tcp = boost::asio::ip::tcp;
class Session : public std::enable_shared_from_this<Session> {
public:
    Session(tcp::socket socket) : socket_(std::move(socket)) {}
    void start() {
        send_next();
    }
private:
    void send_next() {
        std::string json = generate_json();
        boost::asio::async_write(socket_, boost::asio::buffer(json + "\n"),
            [self = shared_from_this()](boost::system::error_code ec, std::size_t) {
                if (!ec) {
                    self->send_next();
                }
            });
    }
    std::string generate_json() {
        static int cnt = 0;
        cnt++;
        std::string instrument = "RELIANCE";
        double bid = 2850.25 + cnt * 0.01;
        double ask = 2850.75 + cnt * 0.01;
        uint64_t timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::high_resolution_clock::now().time_since_epoch()).count();
        return fmt::format(R"({{"instrument":"{}","bid":{},"ask":{},"timestamp_ns":{}}})",
                           instrument, bid, ask, timestamp_ns);
    }
    tcp::socket socket_;
};

class TCPServer {
public:
    TCPServer(boost::asio::io_context& ioc, short port)
        : acceptor_(ioc, tcp::endpoint(tcp::v4(), port)) {
        do_accept();
    }

private:
    void do_accept() {
        acceptor_.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    std::make_shared<Session>(std::move(socket))->start();
                }
                do_accept();
            });
    }
    tcp::acceptor acceptor_;
};