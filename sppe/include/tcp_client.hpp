#pragma once

#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <cstring>
#include <string>
#include <stdexcept>
#include <vector>

#include <fmt/core.h>
#include "common.hpp"

namespace mds {

/**
 * High-performance TCP Client using POSIX sockets
 *
 * Optimizations:
 * 1. TCP_NODELAY - Disable Nagle's algorithm
 * 2. Configurable receive buffer size
 * 3. Non-blocking option for polling
 */
class TcpClient {
private:
    int fd_ = -1;
    std::string host_;
    uint16_t port_;
    bool connected_ = false;

    // Receive buffer
    static constexpr size_t RECV_BUFFER_SIZE = 64 * 1024;
    std::vector<char> recv_buffer_;
    size_t buffer_pos_ = 0;

public:
    TcpClient(const std::string& host, uint16_t port)
        : host_(host), port_(port), recv_buffer_(RECV_BUFFER_SIZE) {}

    ~TcpClient() {
        disconnect();
    }

    // Non-copyable, non-movable
    TcpClient(const TcpClient&) = delete;
    TcpClient& operator=(const TcpClient&) = delete;

    /**
     * Connect to the server
     *
     * @param blocking Whether to use blocking I/O
     * @return true if connection successful
     */
    bool connect(bool blocking = true) {
        fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (fd_ == -1) {
            return false;
        }

        // Server address
        struct sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port_);

        if (inet_pton(AF_INET, host_.c_str(), &addr.sin_addr) <= 0) {
            close(fd_);
            fd_ = -1;
            return false;
        }

        // Connect
        if (::connect(fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
            close(fd_);
            fd_ = -1;
            return false;
        }

        // Apply optimizations
        optimize_socket(fd_);

        // Set blocking mode
        if (!blocking) {
            int flags = fcntl(fd_, F_GETFL, 0);
            if (flags != -1) {
                fcntl(fd_, F_SETFL, flags | O_NONBLOCK);
            }
        }

        connected_ = true;
        return true;
    }

    /**
     * Disconnect from the server
     */
    void disconnect() {
        if (fd_ != -1) {
            close(fd_);
            fd_ = -1;
        }
        connected_ = false;
    }

    /**
     * Receive data from the server
     *
     * @param buffer Buffer to store received data
     * @param max_len Maximum number of bytes to receive
     * @return Number of bytes received, -1 on error, 0 on disconnect
     */
    ssize_t receive(char* buffer, size_t max_len) {
        if (!connected_) return -1;

        ssize_t received = recv(fd_, buffer, max_len, 0);

        if (received == 0) {
            // Server disconnected
            connected_ = false;
        } else if (received < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                connected_ = false;
            }
        }

        return received;
    }

    /**
     * Receive a line (newline-delimited message)
     * Useful for JSON messages
     *
     * @param line Output string for the received line
     * @return true if a complete line was received
     */
    bool receive_line(std::string& line) {
        if (!connected_) return false;

        // Try to receive more data
        ssize_t received = recv(fd_, recv_buffer_.data() + buffer_pos_,
                               RECV_BUFFER_SIZE - buffer_pos_, 0);

        if (received > 0) {
            buffer_pos_ += static_cast<size_t>(received);
        } else if (received == 0) {
            connected_ = false;
            return false;
        } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
            connected_ = false;
            return false;
        }

        // Look for newline in buffer
        for (size_t i = 0; i < buffer_pos_; ++i) {
            if (recv_buffer_[i] == '\n') {
                line.assign(recv_buffer_.data(), i);

                // Shift remaining data to front of buffer
                size_t remaining = buffer_pos_ - i - 1;
                if (remaining > 0) {
                    std::memmove(recv_buffer_.data(), recv_buffer_.data() + i + 1, remaining);
                }
                buffer_pos_ = remaining;

                return true;
            }
        }

        return false;
    }

    /**
     * Check if connected
     */
    bool is_connected() const {
        return connected_;
    }

    /**
     * Get the socket file descriptor
     */
    int fd() const {
        return fd_;
    }

private:
    /**
     * Apply performance optimizations to the socket
     */
    void optimize_socket(int fd) {
        int opt = 1;

        // Disable Nagle's algorithm
        if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt)) < 0) {
            fmt::print("[WARN] Failed to set TCP_NODELAY\n");
        }

#ifdef PLATFORM_LINUX
        // Enable TCP_QUICKACK (Linux only)
        if (setsockopt(fd, IPPROTO_TCP, TCP_QUICKACK, &opt, sizeof(opt)) < 0) {
            fmt::print("[WARN] Failed to set TCP_QUICKACK\n");
        }
#endif

        // Set receive buffer size
        int rcvbuf = RECV_BUFFER_SIZE;
        if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf)) < 0) {
            fmt::print("[WARN] Failed to set SO_RCVBUF\n");
        }
    }
};

} // namespace mds
