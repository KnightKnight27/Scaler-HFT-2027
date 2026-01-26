#pragma once
#include <boost/asio.hpp>
#include <vector>
#include <memory>
#include <atomic>

namespace mds {

using tcp = boost::asio::ip::tcp;

class TCPServer {
public:
    TCPServer(boost::asio::io_context& io, int port)
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)) {}

    void start() { accept(); }

    void broadcast(const std::string& msg) {
        auto data = std::make_shared<std::string>(msg + "\n");

        for (auto& c : clients_) {
            boost::asio::async_write(
                *c, boost::asio::buffer(*data),
                [data](auto, auto) {}
            );
        }
    }

    size_t clients() const {
        return clients_.size();
    }

private:
    void accept() {
        auto sock = std::make_shared<tcp::socket>(
            acceptor_.get_executor());

        acceptor_.async_accept(*sock, [=](auto ec) {
            if (!ec) {
                sock->set_option(tcp::no_delay(true));
                sock->non_blocking(true);
                clients_.push_back(sock);
            }
            accept();
        });
    }

    tcp::acceptor acceptor_;
    std::vector<std::shared_ptr<tcp::socket>> clients_;
};

}
