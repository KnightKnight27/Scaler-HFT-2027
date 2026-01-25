#pragma once

#include <boost/asio.hpp>
#include <fmt/core.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <netinet/in.h>

namespace market_data {

using boost::asio::ip::tcp;

// Apply all low-latency socket optimizations
inline void optimize_socket_for_low_latency(tcp::socket& socket) {
    boost::system::error_code ec;
    auto native_handle = socket.native_handle();

    // 1. Disable Nagle's algorithm - send data immediately
    socket.set_option(tcp::no_delay(true), ec);

    // 2. Enable TCP_QUICKACK (Linux only) - send ACKs immediately
#ifdef TCP_QUICKACK
    int quickack = 1;
    setsockopt(native_handle, IPPROTO_TCP, TCP_QUICKACK, &quickack, sizeof(quickack));
#endif

    // 3. Set socket buffer sizes (smaller for lower latency, larger for throughput)
    // For low-latency, we want smaller buffers to reduce queuing delay
    socket.set_option(boost::asio::socket_base::send_buffer_size(64 * 1024), ec);
    socket.set_option(boost::asio::socket_base::receive_buffer_size(64 * 1024), ec);

    // 4. Enable SO_KEEPALIVE to detect dead connections
    socket.set_option(boost::asio::socket_base::keep_alive(true), ec);

    // 5. Set TCP keepalive parameters (Linux only)
#ifdef TCP_KEEPIDLE
    int keepidle = 10;   // Start keepalive after 10 seconds of idle
    int keepintvl = 5;   // Send keepalive every 5 seconds
    int keepcnt = 3;     // Close after 3 failed keepalives
    setsockopt(native_handle, IPPROTO_TCP, TCP_KEEPIDLE, &keepidle, sizeof(keepidle));
    setsockopt(native_handle, IPPROTO_TCP, TCP_KEEPINTVL, &keepintvl, sizeof(keepintvl));
    setsockopt(native_handle, IPPROTO_TCP, TCP_KEEPCNT, &keepcnt, sizeof(keepcnt));
#endif

    // 6. Disable delayed ACKs via TCP_NODELAY is already done above

    // 7. Enable busy polling (Linux 3.11+) - kernel spins instead of sleeping
#ifdef SO_BUSY_POLL
    int busy_poll_usec = 50;  // Busy poll for 50 microseconds
    setsockopt(native_handle, SOL_SOCKET, SO_BUSY_POLL, &busy_poll_usec, sizeof(busy_poll_usec));
#endif

    // 8. Set socket priority (Linux only)
#ifdef SO_PRIORITY
    int priority = 6;  // Higher priority (0-6, 6 is highest for non-root)
    setsockopt(native_handle, SOL_SOCKET, SO_PRIORITY, &priority, sizeof(priority));
#endif
}

// Apply optimizations to acceptor socket
inline void optimize_acceptor(tcp::acceptor& acceptor) {
    boost::system::error_code ec;

    // Allow address reuse for quick restart
    acceptor.set_option(boost::asio::socket_base::reuse_address(true), ec);

    // Set backlog for pending connections
    // Already set in listen(), but can adjust if needed
}

// Print socket options for debugging
inline void print_socket_options(tcp::socket& socket, const char* label) {
    boost::system::error_code ec;

    tcp::no_delay no_delay_opt;
    socket.get_option(no_delay_opt, ec);

    boost::asio::socket_base::send_buffer_size send_buf;
    socket.get_option(send_buf, ec);

    boost::asio::socket_base::receive_buffer_size recv_buf;
    socket.get_option(recv_buf, ec);

    fmt::print("[{}] Socket options: no_delay={}, send_buf={}, recv_buf={}\n",
               label,
               no_delay_opt.value(),
               send_buf.value(),
               recv_buf.value());
}

} // namespace market_data
