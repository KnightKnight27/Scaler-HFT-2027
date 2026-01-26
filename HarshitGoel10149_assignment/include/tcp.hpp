#pragma once
#include "defs.hpp"
#include <netinet/tcp.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <cerrno>
#include <cstdio>

namespace tcp
{

    // Socket configuration
    struct SocketConfig
    {
        int send_buffer_size = 16 * 1024 * 1024; // 16MB
        int recv_buffer_size = 16 * 1024 * 1024; // 16MB
        bool no_delay = true;                    // Disable Nagle
        bool quick_ack = true;                   // TCP_QUICKACK
        bool cork = false;                       // TCP_CORK
        bool defer_accept = true;                // TCP_DEFER_ACCEPT
        int keepalive = 1;                       // Enable keepalive
        int keepidle = 1;                        // 1 second
        int keepintvl = 1;                       // 1 second interval
        int keepcnt = 3;                         // 3 tries
        int priority = 6;                        // Interactive priority
    };

    // Set socket options
    FORCE_INLINE bool set_socket_options(int fd, const SocketConfig &config)
    {
        // Set send buffer size
        if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF,
                       &config.send_buffer_size, sizeof(config.send_buffer_size)) < 0)
        {
            perror("setsockopt SO_SNDBUF");
            return false;
        }

        // Set receive buffer size
        if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF,
                       &config.recv_buffer_size, sizeof(config.recv_buffer_size)) < 0)
        {
            perror("setsockopt SO_RCVBUF");
            return false;
        }

        // Disable Nagle's algorithm (TCP_NODELAY)
        if (config.no_delay)
        {
            int flag = 1;
            if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag)) < 0)
            {
                perror("setsockopt TCP_NODELAY");
                return false;
            }
        }

        // Enable TCP quick ACK
        if (config.quick_ack)
        {
            int flag = 1;
            if (setsockopt(fd, IPPROTO_TCP, TCP_QUICKACK, &flag, sizeof(flag)) < 0)
            {
                perror("setsockopt TCP_QUICKACK");
                // Non-fatal
            }
        }

        // Set TCP cork (for batching)
        if (config.cork)
        {
            int flag = 1;
            if (setsockopt(fd, IPPROTO_TCP, TCP_CORK, &flag, sizeof(flag)) < 0)
            {
                perror("setsockopt TCP_CORK");
                // Non-fatal
            }
        }

        // Set TCP defer accept
        if (config.defer_accept)
        {
            int flag = 1;
            if (setsockopt(fd, IPPROTO_TCP, TCP_DEFER_ACCEPT, &flag, sizeof(flag)) < 0)
            {
                perror("setsockopt TCP_DEFER_ACCEPT");
                // Non-fatal
            }
        }

        // Set keepalive
        if (config.keepalive)
        {
            int flag = 1;
            if (setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &flag, sizeof(flag)) < 0)
            {
                perror("setsockopt SO_KEEPALIVE");
                // Non-fatal
            }

            if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE,
                           &config.keepidle, sizeof(config.keepidle)) < 0)
            {
                perror("setsockopt TCP_KEEPIDLE");
                // Non-fatal
            }

            if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL,
                           &config.keepintvl, sizeof(config.keepintvl)) < 0)
            {
                perror("setsockopt TCP_KEEPINTVL");
                // Non-fatal
            }

            if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT,
                           &config.keepcnt, sizeof(config.keepcnt)) < 0)
            {
                perror("setsockopt TCP_KEEPCNT");
                // Non-fatal
            }
        }

        // Set socket priority
        if (setsockopt(fd, SOL_SOCKET, SO_PRIORITY,
                       &config.priority, sizeof(config.priority)) < 0)
        {
            perror("setsockopt SO_PRIORITY");
            // Non-fatal
        }

        return true;
    }

    // Create TCP server socket
    FORCE_INLINE int create_server(int port = 9000,
                                   const char *addr = "127.0.0.1",
                                   const SocketConfig &config = SocketConfig())
    {
        int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
        if (fd < 0)
        {
            perror("socket creation failed");
            return -1;
        }

        // Set socket options
        if (!set_socket_options(fd, config))
        {
            close(fd);
            return -1;
        }

        // Set REUSEADDR to avoid "address already in use"
        int opt = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
        {
            perror("setsockopt SO_REUSEADDR");
            close(fd);
            return -1;
        }

        // Bind to address
        struct sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        inet_pton(AF_INET, addr, &server_addr.sin_addr);

        if (bind(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
        {
            perror("bind failed");
            close(fd);
            return -1;
        }

        // Listen
        if (listen(fd, 1024) < 0)
        { // Large backlog for high throughput
            perror("listen failed");
            close(fd);
            return -1;
        }

        return fd;
    }

    // Accept client connection
    FORCE_INLINE int accept_client(int server_fd, SocketConfig config = SocketConfig())
    {
        struct sockaddr_in client_addr{};
        socklen_t addr_len = sizeof(client_addr);

        int client_fd = accept4(server_fd, (struct sockaddr *)&client_addr,
                                &addr_len, SOCK_NONBLOCK);
        if (client_fd < 0)
        {
            if (errno != EAGAIN && errno != EWOULDBLOCK)
            {
                perror("accept failed");
            }
            return -1;
        }

        // Set socket options for client
        if (!set_socket_options(client_fd, config))
        {
            close(client_fd);
            return -1;
        }

        // Set TCP_NODELAY for low latency
        int flag = 1;
        setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));

        return client_fd;
    }

    // Create TCP client socket
    FORCE_INLINE int create_client(const char *addr = "127.0.0.1",
                                   int port = 9000,
                                   const SocketConfig &config = SocketConfig())
    {
        int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
        if (fd < 0)
        {
            perror("socket creation failed");
            return -1;
        }

        // Set socket options
        if (!set_socket_options(fd, config))
        {
            close(fd);
            return -1;
        }

        // Connect
        struct sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        inet_pton(AF_INET, addr, &server_addr.sin_addr);

        if (connect(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
        {
            if (errno != EINPROGRESS)
            {
                perror("connect failed");
                close(fd);
                return -1;
            }
        }

        return fd;
    }

    // Send data with error handling
    FORCE_INLINE ssize_t send_data(int fd, const void *buf, size_t len, int flags = 0)
    {
        ssize_t sent = send(fd, buf, len, flags | MSG_NOSIGNAL);
        if (sent < 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                return 0; // Would block
            }
            perror("send failed");
        }
        return sent;
    }

    // Send multiple messages (scatter/gather)
    FORCE_INLINE ssize_t send_messages(int fd, const struct iovec *iov, int iovcnt)
    {
        struct msghdr msg{};
        msg.msg_iov = const_cast<struct iovec *>(iov);
        msg.msg_iovlen = iovcnt;

        ssize_t sent = sendmsg(fd, &msg, MSG_NOSIGNAL);
        if (sent < 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                return 0;
            }
            perror("sendmsg failed");
        }
        return sent;
    }

    // Send multiple messages in batch (Linux specific)
    FORCE_INLINE ssize_t send_messages_batch(int fd, struct mmsghdr *msgs, unsigned int vlen)
    {
        ssize_t sent = sendmmsg(fd, msgs, vlen, MSG_NOSIGNAL);
        if (sent < 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                return 0;
            }
            perror("sendmmsg failed");
        }
        return sent;
    }

    // Receive data
    FORCE_INLINE ssize_t recv_data(int fd, void *buf, size_t len, int flags = 0)
    {
        ssize_t received = recv(fd, buf, len, flags);
        if (received < 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                return 0; // Would block
            }
            perror("recv failed");
        }
        return received;
    }

    // Set socket to blocking mode
    FORCE_INLINE bool set_blocking(int fd, bool blocking)
    {
        int flags = fcntl(fd, F_GETFL, 0);
        if (flags < 0)
        {
            perror("fcntl F_GETFL");
            return false;
        }

        if (blocking)
        {
            flags &= ~O_NONBLOCK;
        }
        else
        {
            flags |= O_NONBLOCK;
        }

        if (fcntl(fd, F_SETFL, flags) < 0)
        {
            perror("fcntl F_SETFL");
            return false;
        }

        return true;
    }

    // Get socket error
    FORCE_INLINE int get_socket_error(int fd)
    {
        int error = 0;
        socklen_t len = sizeof(error);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &len) < 0)
        {
            return errno;
        }
        return error;
    }

    // Check if socket is connected
    FORCE_INLINE bool is_connected(int fd)
    {
        char buf[1];
        ssize_t ret = recv(fd, buf, sizeof(buf), MSG_PEEK | MSG_DONTWAIT);
        if (ret == 0)
        {
            return false; // Connection closed
        }
        if (ret < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
        {
            return false; // Error occurred
        }
        return true;
    }

    // Close socket
    FORCE_INLINE void close_socket(int fd)
    {
        if (fd >= 0)
        {
            // Disable linger to avoid TIME_WAIT
            struct linger linger_opt = {1, 0}; // 1=on, 0=linger_sec
            setsockopt(fd, SOL_SOCKET, SO_LINGER, &linger_opt, sizeof(linger_opt));

            close(fd);
        }
    }

} // namespace tcp