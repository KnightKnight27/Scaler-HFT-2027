#pragma once

#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <cerrno>
#include <cstring>
#include <string>
#include <vector>
#include <stdexcept>
#include <functional>

#include <fmt/core.h>
#include "common.hpp"

namespace mds {

/**
 * High-performance TCP Server using POSIX sockets
 *
 * Optimizations:
 * 1. TCP_NODELAY - Disable Nagle's algorithm for lower latency
 * 2. Non-blocking sockets with poll()
 * 3. SO_REUSEADDR for quick restart
 * 4. Configurable send buffer size
 * 5. TCP_QUICKACK on Linux for immediate ACKs
 * 6. SO_BUSY_POLL on Linux for reduced latency
 * 7. TCP_CORK disabled for immediate sends
 */
class TcpServer {
private:
    int listen_fd_ = -1;
    std::vector<int> client_fds_;
    uint16_t port_;
    bool running_ = false;

    // Send buffer for batching (reduces syscalls)
    static constexpr size_t SEND_BUFFER_SIZE = 64 * 1024;

    // Busy poll timeout in microseconds (Linux only)
    static constexpr int BUSY_POLL_US = 50;

public:
    explicit TcpServer(uint16_t port) : port_(port) {}

    ~TcpServer() {
        stop();
    }

    // Non-copyable, non-movable
    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    /**
     * Start the TCP server
     */
    void start() {
        // Create socket
        listen_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_fd_ == -1) {
            throw std::runtime_error("Failed to create socket: " +
                                   std::string(strerror(errno)));
        }

        // Set socket options
        int opt = 1;

        // Allow address reuse
        if (setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
            close(listen_fd_);
            throw std::runtime_error("Failed to set SO_REUSEADDR");
        }

        // Set non-blocking
        int flags = fcntl(listen_fd_, F_GETFL, 0);
        if (flags == -1 || fcntl(listen_fd_, F_SETFL, flags | O_NONBLOCK) == -1) {
            close(listen_fd_);
            throw std::runtime_error("Failed to set non-blocking mode");
        }

        // Bind
        struct sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = inet_addr(TCP_HOST);
        addr.sin_port = htons(port_);

        if (bind(listen_fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
            close(listen_fd_);
            throw std::runtime_error("Failed to bind: " + std::string(strerror(errno)));
        }

        // Listen
        if (listen(listen_fd_, SOMAXCONN) < 0) {
            close(listen_fd_);
            throw std::runtime_error("Failed to listen: " + std::string(strerror(errno)));
        }

        running_ = true;
    }

    /**
     * Stop the server and close all connections
     */
    void stop() {
        running_ = false;

        for (int fd : client_fds_) {
            if (fd != -1) {
                close(fd);
            }
        }
        client_fds_.clear();

        if (listen_fd_ != -1) {
            close(listen_fd_);
            listen_fd_ = -1;
        }
    }

    /**
     * Accept new connections (non-blocking)
     * Call this periodically to accept pending connections
     */
    void accept_connections() {
        while (true) {
            struct sockaddr_in client_addr{};
            socklen_t addr_len = sizeof(client_addr);

            int client_fd = accept(listen_fd_,
                                  reinterpret_cast<struct sockaddr*>(&client_addr),
                                  &addr_len);

            if (client_fd < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;  // No more pending connections
                }
                // Other error, continue
                continue;
            }

            // Optimize the new client socket
            optimize_socket(client_fd);

            client_fds_.push_back(client_fd);

            fmt::print("[SERVER] New client connected from {}:{}\n",
                      inet_ntoa(client_addr.sin_addr),
                      ntohs(client_addr.sin_port));
        }
    }

    /**
     * Broadcast data to all connected clients
     *
     * @param data Pointer to data to send
     * @param len Length of data
     * @return Number of clients successfully sent to
     */
    size_t broadcast(const void* data, size_t len) {
        size_t sent_count = 0;
        std::vector<int> failed_fds;

        for (int fd : client_fds_) {
            if (fd == -1) continue;

            ssize_t sent = send(fd, data, len, MSG_NOSIGNAL);
            if (sent < 0) {
                if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    // Client disconnected or error
                    failed_fds.push_back(fd);
                }
            } else {
                sent_count++;
            }
        }

        // Remove failed connections
        for (int fd : failed_fds) {
            close(fd);
            client_fds_.erase(
                std::remove(client_fds_.begin(), client_fds_.end(), fd),
                client_fds_.end()
            );
            fmt::print("[SERVER] Client disconnected\n");
        }

        return sent_count;
    }

    /**
     * Get number of connected clients
     */
    size_t client_count() const {
        return client_fds_.size();
    }

    /**
     * Check if server is running
     */
    bool is_running() const {
        return running_;
    }

private:
    /**
     * Apply performance optimizations to a socket
     */
    void optimize_socket(int fd) {
        int opt = 1;

        // Disable Nagle's algorithm for lower latency
        if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt)) < 0) {
            fmt::print("[WARN] Failed to set TCP_NODELAY\n");
        }

#ifdef PLATFORM_LINUX
        // Enable TCP_QUICKACK for immediate ACKs (Linux only)
        if (setsockopt(fd, IPPROTO_TCP, TCP_QUICKACK, &opt, sizeof(opt)) < 0) {
            fmt::print("[WARN] Failed to set TCP_QUICKACK\n");
        }

        // Disable TCP_CORK to ensure immediate sends
        opt = 0;
        setsockopt(fd, IPPROTO_TCP, TCP_CORK, &opt, sizeof(opt));
        opt = 1;

        // Enable busy polling for reduced latency (requires CAP_NET_ADMIN or root)
        int busy_poll = BUSY_POLL_US;
        setsockopt(fd, SOL_SOCKET, SO_BUSY_POLL, &busy_poll, sizeof(busy_poll));

        // Set socket priority for QoS (optional)
        int priority = 6;  // High priority
        setsockopt(fd, SOL_SOCKET, SO_PRIORITY, &priority, sizeof(priority));
#endif

        // Set send buffer size
        int sndbuf = SEND_BUFFER_SIZE;
        if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf)) < 0) {
            fmt::print("[WARN] Failed to set SO_SNDBUF\n");
        }

        // Set low-latency mode on macOS
#ifdef PLATFORM_MACOS
        // TCP_NOOPT disables TCP options for slightly lower overhead
        // setsockopt(fd, IPPROTO_TCP, TCP_NOOPT, &opt, sizeof(opt));
#endif

        // Set non-blocking
        int flags = fcntl(fd, F_GETFL, 0);
        if (flags != -1) {
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        }
    }
};

} // namespace mds
