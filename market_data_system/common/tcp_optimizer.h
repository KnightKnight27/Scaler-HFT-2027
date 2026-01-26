#pragma once

#include <sys/socket.h>
#include <netinet/tcp.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <fmt/format.h>

// macOS compatibility - define missing constants
#ifndef IPTOS_LOWDELAY
#define IPTOS_LOWDELAY 0x10
#endif
#ifndef IPTOS_RELIABILITY
#define IPTOS_RELIABILITY 0x04
#endif

/// TCP socket optimization for HFT
/// Applies various socket options to minimize latency
class TCPOptimizer {
public:
    /// Apply all HFT optimizations to a socket
    /// Returns true if all optimizations succeeded
    static bool optimize_socket(int fd) {
        bool success = true;
        int flag = 1;

        // 1. TCP_NODELAY - Disable Nagle's algorithm (CRITICAL for HFT)
        // Sends packets immediately instead of buffering for coalescing
        if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set TCP_NODELAY: {}\n", strerror(errno));
            success = false;
        }

        // 2. SO_REUSEADDR - Allow rapid restart of server
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &flag, sizeof(flag)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set SO_REUSEADDR: {}\n", strerror(errno));
            success = false;
        }

        // 3. SO_REUSEPORT - Load balance across multiple threads/processes
        #ifdef SO_REUSEPORT
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &flag, sizeof(flag)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set SO_REUSEPORT: {}\n", strerror(errno));
            success = false;
        }
        #endif

        // 4. Increase send buffer size (2MB for burst handling)
        int send_buf = 2 * 1024 * 1024;
        if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_buf, sizeof(send_buf)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set SO_SNDBUF: {}\n", strerror(errno));
            success = false;
        }

        // 5. Increase receive buffer size (2MB)
        int recv_buf = 2 * 1024 * 1024;
        if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &recv_buf, sizeof(recv_buf)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set SO_RCVBUF: {}\n", strerror(errno));
            success = false;
        }

        // 6. Set socket to non-blocking mode
        int flags = fcntl(fd, F_GETFL, 0);
        if (flags >= 0) {
            if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
                fmt::print(stderr, "[WARN] Failed to set O_NONBLOCK: {}\n", strerror(errno));
                success = false;
            }
        }

        // 7. TCP_QUICKACK - Disable delayed ACKs (Linux-specific)
        #ifdef TCP_QUICKACK
        if (setsockopt(fd, IPPROTO_TCP, TCP_QUICKACK, &flag, sizeof(flag)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set TCP_QUICKACK: {}\n", strerror(errno));
            success = false;
        }
        #endif

        // 8. SO_KEEPALIVE - Detect dead connections
        if (setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &flag, sizeof(flag)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set SO_KEEPALIVE: {}\n", strerror(errno));
            success = false;
        }

        // 9. Set low latency TOS (Type of Service) for QoS
        int tos = IPTOS_LOWDELAY | IPTOS_RELIABILITY;
        if (setsockopt(fd, IPPROTO_IP, IP_TOS, &tos, sizeof(tos)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set IP_TOS: {}\n", strerror(errno));
            success = false;
        }

        // 10. SO_PRIORITY - Socket priority for QoS (Linux-specific)
        #ifdef SO_PRIORITY
        int priority = 6;  // High priority
        if (setsockopt(fd, SOL_SOCKET, SO_PRIORITY, &priority, sizeof(priority)) < 0) {
            fmt::print(stderr, "[WARN] Failed to set SO_PRIORITY: {}\n", strerror(errno));
            success = false;
        }
        #endif

        return success;
    }
};
