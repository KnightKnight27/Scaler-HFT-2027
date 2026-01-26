#include "defs.hpp"
#include "tcp.hpp"
#include "fast_time.hpp"
#include "message.hpp"
#include <iostream>
#include <vector>
#include <atomic>
#include <csignal>
#include <cstring>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <sys/epoll.h>

// Global variables
static volatile std::sig_atomic_t g_running = 1;

// Signal handler
void signal_handler(int signal)
{
    g_running = 0;
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
}

// Statistics
struct TCPStats
{
    std::atomic<uint64_t> messages_received{0};
    std::atomic<uint64_t> bytes_received{0};
    std::atomic<uint64_t> parse_errors{0};
    std::atomic<uint64_t> total_latency_ns{0};
    uint64_t min_latency_ns{UINT64_MAX};
    uint64_t max_latency_ns{0};
};

// Main TCP consumer class
class TCPConsumer
{
private:
    int tcp_socket_;
    TCPStats stats_;
    uint64_t last_stat_time_{0};

    // Receive buffer
    static constexpr size_t BUFFER_SIZE = 65536;
    char receive_buffer_[BUFFER_SIZE];
    size_t buffer_pos_{0};

public:
    TCPConsumer() : tcp_socket_(-1) {}

    bool initialize()
    {
        std::cout << "Initializing TCP Consumer..." << std::endl;

        // Initialize fast time
        FastTime::init();

        // Create TCP client
        tcp::SocketConfig config;
        config.recv_buffer_size = 64 * 1024 * 1024; // 64MB
        config.no_delay = true;
        config.quick_ack = true;

        tcp_socket_ = tcp::create_client("127.0.0.1", 9000, config);
        if (tcp_socket_ < 0)
        {
            std::cerr << "Failed to create TCP client" << std::endl;
            return false;
        }

        std::cout << "TCP client connected to 127.0.0.1:9000" << std::endl;

        // Wait for connection to be ready
        fd_set writefds;
        FD_ZERO(&writefds);
        FD_SET(tcp_socket_, &writefds);

        struct timeval timeout{};
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;

        if (select(tcp_socket_ + 1, nullptr, &writefds, nullptr, &timeout) <= 0)
        {
            std::cerr << "TCP connection timeout" << std::endl;
            return false;
        }

        // Check connection status
        int error = 0;
        socklen_t len = sizeof(error);
        if (getsockopt(tcp_socket_, SOL_SOCKET, SO_ERROR, &error, &len) < 0 || error != 0)
        {
            std::cerr << "TCP connection failed: " << strerror(error) << std::endl;
            return false;
        }

        // Set signal handler
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);

        return true;
    }

    void run()
    {
        std::cout << "Starting TCP consumer main loop..." << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;

        // Create epoll for efficient I/O
        int epoll_fd = epoll_create1(0);
        if (epoll_fd < 0)
        {
            perror("epoll_create1");
            return;
        }

        struct epoll_event event{};
        event.events = EPOLLIN | EPOLLET; // Edge-triggered
        event.data.fd = tcp_socket_;

        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, tcp_socket_, &event) < 0)
        {
            perror("epoll_ctl");
            close(epoll_fd);
            return;
        }

        struct epoll_event events[10];
        last_stat_time_ = FastTime::now_ns();

        // Main loop
        while (g_running)
        {
            int nfds = epoll_wait(epoll_fd, events, 10, 100); // 100ms timeout

            for (int i = 0; i < nfds; ++i)
            {
                if (events[i].data.fd == tcp_socket_)
                {
                    receive_data();
                }
            }

            // Print statistics every second
            const uint64_t now = FastTime::now_ns();
            if (now - last_stat_time_ >= 1000000000ULL)
            {
                print_statistics();
                last_stat_time_ = now;
            }

            // Check if connection is still alive
            if (!tcp::is_connected(tcp_socket_))
            {
                std::cerr << "TCP connection lost, reconnecting..." << std::endl;
                reconnect();
            }
        }

        close(epoll_fd);
    }

    void cleanup()
    {
        std::cout << "Cleaning up TCP consumer..." << std::endl;

        if (tcp_socket_ >= 0)
        {
            tcp::close_socket(tcp_socket_);
            tcp_socket_ = -1;
        }

        print_statistics();

        std::cout << "TCP consumer shutdown complete" << std::endl;
    }

private:
    void receive_data()
    {
        ssize_t received;

        do
        {
            received = recv(tcp_socket_,
                            receive_buffer_ + buffer_pos_,
                            BUFFER_SIZE - buffer_pos_,
                            MSG_DONTWAIT);

            if (received > 0)
            {
                buffer_pos_ += received;
                stats_.bytes_received.fetch_add(received, std::memory_order_relaxed);
                process_buffer();
            }
            else if (received == 0)
            {
                // Connection closed
                std::cerr << "TCP connection closed by server" << std::endl;
                g_running = 0;
                break;
            }
            else if (errno != EAGAIN && errno != EWOULDBLOCK)
            {
                perror("recv failed");
                g_running = 0;
                break;
            }
        } while (received > 0);
    }

    void process_buffer()
    {
        char *start = receive_buffer_;
        char *end = receive_buffer_ + buffer_pos_;

        while (start < end)
        {
            // Look for message delimiter (newline or closing brace)
            char *msg_end = nullptr;

            // Try to find complete JSON object
            for (char *p = start; p < end; ++p)
            {
                if (*p == '}')
                {
                    msg_end = p + 1;
                    break;
                }
            }

            if (!msg_end)
            {
                // Incomplete message, move to beginning of buffer
                if (start != receive_buffer_)
                {
                    size_t remaining = end - start;
                    memmove(receive_buffer_, start, remaining);
                    buffer_pos_ = remaining;
                }
                break;
            }

            // Process complete message
            size_t msg_len = msg_end - start;
            process_message(start, msg_len);

            start = msg_end;
        }

        if (start == end)
        {
            buffer_pos_ = 0;
        }
    }

    FORCE_INLINE HOT_CODE void process_message(const char *json, size_t /* len */)
    {
        Message msg;

        if (msg.from_json(json))
        {
            // Calculate latency with sanity check
            const uint64_t now_ns = FastTime::now_ns();

            // Ensure no underflow (timestamp in the future means clock sync issue)
            uint64_t latency_ns = 0;
            if (now_ns > msg.timestamp_ns && msg.timestamp_ns > 0)
            {
                latency_ns = now_ns - msg.timestamp_ns;
                // Sanity check: if latency > 10 seconds, likely a parsing error
                if (latency_ns > 10000000000ULL)
                {
                    latency_ns = 0; // Ignore this reading
                }
            }

            // Update statistics
            stats_.messages_received.fetch_add(1, std::memory_order_relaxed);

            if (latency_ns > 0)
            {
                stats_.total_latency_ns.fetch_add(latency_ns, std::memory_order_relaxed);

                // Update min/max
                uint64_t current_min = stats_.min_latency_ns;
                while (latency_ns < current_min)
                {
                    if (__atomic_compare_exchange_n(&stats_.min_latency_ns,
                                                    &current_min, latency_ns,
                                                    false, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
                    {
                        break;
                    }
                }

                uint64_t current_max = stats_.max_latency_ns;
                while (latency_ns > current_max)
                {
                    if (__atomic_compare_exchange_n(&stats_.max_latency_ns,
                                                    &current_max, latency_ns,
                                                    false, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
                    {
                        break;
                    }
                }
            }

            // Optional: Process message
            // process_tcp_message(msg);
        }
        else
        {
            stats_.parse_errors.fetch_add(1, std::memory_order_relaxed);
        }
    }

    void reconnect()
    {
        tcp::close_socket(tcp_socket_);

        // Try to reconnect
        int attempts = 0;
        while (g_running && attempts < 10)
        {
            std::cout << "Reconnection attempt " << (attempts + 1) << "/10" << std::endl;

            tcp_socket_ = tcp::create_client("127.0.0.1", 9000);
            if (tcp_socket_ >= 0 && tcp::is_connected(tcp_socket_))
            {
                std::cout << "Reconnected successfully" << std::endl;
                return;
            }

            sleep(1);
            attempts++;
        }

        std::cerr << "Failed to reconnect after 10 attempts" << std::endl;
        g_running = 0;
    }

    void print_statistics()
    {
        const uint64_t messages = stats_.messages_received.load(std::memory_order_relaxed);
        const uint64_t bytes = stats_.bytes_received.load(std::memory_order_relaxed);
        const uint64_t errors = stats_.parse_errors.load(std::memory_order_relaxed);
        const uint64_t total_latency = stats_.total_latency_ns.load(std::memory_order_relaxed);
        const uint64_t min_latency = stats_.min_latency_ns == UINT64_MAX ? 0 : stats_.min_latency_ns;
        const uint64_t max_latency = stats_.max_latency_ns;

        const double avg_latency = messages > 0 ? static_cast<double>(total_latency) / messages : 0;

        std::cout << "\n=== TCP Consumer Statistics ===" << std::endl;
        std::cout << "Messages received: " << messages << std::endl;
        std::cout << "Bytes received: " << bytes << " (" << bytes / (1024.0 * 1024.0) << " MB)" << std::endl;
        std::cout << "Throughput: " << (messages * 64.0) / (1024.0 * 1024.0) << " MB/s" << std::endl;
        std::cout << "Avg latency: " << avg_latency << " ns" << std::endl;
        std::cout << "Min latency: " << min_latency << " ns" << std::endl;
        std::cout << "Max latency: " << max_latency << " ns" << std::endl;
        std::cout << "Parse errors: " << errors << std::endl;
    }
};

int main()
{
    // Pin to CPU 2
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(2, &cpuset);
    if (pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset) != 0)
    {
        std::cerr << "Warning: Could not set CPU affinity" << std::endl;
    }

    TCPConsumer consumer;

    if (!consumer.initialize())
    {
        std::cerr << "Failed to initialize TCP consumer" << std::endl;
        return 1;
    }

    consumer.run();

    consumer.cleanup();

    return 0;
}