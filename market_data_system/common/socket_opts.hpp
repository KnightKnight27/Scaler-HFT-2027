#pragma once
#include <boost/asio.hpp>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <netinet/in.h>

namespace market_data {

using boost::asio::ip::tcp;

inline void optimize_socket(tcp::socket& socket) {
    boost::system::error_code ec;
    socket.set_option(tcp::no_delay(true), ec);
    socket.set_option(boost::asio::socket_base::send_buffer_size(64 * 1024), ec);
    socket.set_option(boost::asio::socket_base::receive_buffer_size(64 * 1024), ec);
    socket.set_option(boost::asio::socket_base::keep_alive(true), ec);
#ifdef TCP_QUICKACK
    int quickack = 1;
    setsockopt(socket.native_handle(), IPPROTO_TCP, TCP_QUICKACK, &quickack, sizeof(quickack));
#endif
#ifdef SO_BUSY_POLL
    int busy_poll = 50;
    setsockopt(socket.native_handle(), SOL_SOCKET, SO_BUSY_POLL, &busy_poll, sizeof(busy_poll));
#endif
}

inline void optimize_acceptor(tcp::acceptor& acceptor) {
    boost::system::error_code ec;
    acceptor.set_option(boost::asio::socket_base::reuse_address(true), ec);
}

} // namespace market_data
