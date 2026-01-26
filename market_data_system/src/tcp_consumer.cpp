// Process C - TCP Consumer
// Reads market data over TCP loopback socket

#include <fmt/core.h>
#ifdef __linux__
#include <sched.h>
#endif
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <cstring>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

#include "market_data.h"

// Format timestamp for logging
std::string format_time() {
    auto now = std::chrono::system_clock::now();
    auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        now.time_since_epoch()).count() % 1000000000;
    auto time = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&time);

    std::ostringstream oss;
    oss << std::put_time(&tm, "%H:%M:%S") << "." << std::setfill('0') << std::setw(9) << ns;
    return oss.str();
}

// Connect to TCP server
int connect_tcp() {
    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd == -1) {
        fmt::print("Error: socket creation failed\n");
        return -1;
    }

    // Disable Nagle's algorithm
    int opt = 1;
    setsockopt(sock_fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(TCP_HOST);
    server_addr.sin_port = htons(TCP_PORT);

    if (connect(sock_fd, (sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        fmt::print("Error: connect failed - is publisher running?\n");
        close(sock_fd);
        return -1;
    }

    // Set non-blocking mode
    int flags = fcntl(sock_fd, F_GETFL, 0);
    fcntl(sock_fd, F_SETFL, flags | O_NONBLOCK);

    fmt::print("[TCP Consumer] Connected to {}:{} (non-blocking)\n", TCP_HOST, TCP_PORT);
    return sock_fd;
}

// Simple JSON parser for timestamp extraction
int64_t extract_timestamp(const std::string& json) {
    size_t pos = json.find("\"timestamp_ns\":");
    if (pos == std::string::npos) return 0;

    pos += 15;  // length of "timestamp_ns":
    size_t end = json.find_first_of(",}", pos);
    return std::stoll(json.substr(pos, end - pos));
}

// Pin thread to specific CPU core (Linux only)
void set_cpu_affinity(int cpu_id) {
#ifdef __linux__
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);
    if (sched_setaffinity(0, sizeof(cpuset), &cpuset) == 0) {
        fmt::print("[TCP Consumer] Pinned to CPU {}\n", cpu_id);
    }
#endif
}

int main() {
    fmt::print("=== TCP Consumer (Process C) ===\n");

    set_cpu_affinity(2);  // Pin to CPU 2

    int sock_fd = connect_tcp();
    if (sock_fd == -1) {
        fmt::print("Make sure publisher (Process A) is running first!\n");
        return 1;
    }

    fmt::print("[TCP Consumer] Reading market data...\n\n");

    char buffer[4096];
    std::string partial_msg;
    int msg_count = 0;

    // Setup poll for non-blocking I/O
    struct pollfd pfd;
    pfd.fd = sock_fd;
    pfd.events = POLLIN;

    // Main consumer loop
    while (true) {
        // Poll with 100ms timeout
        int ret = poll(&pfd, 1, 100);
        if (ret == 0) continue;  // Timeout, try again
        if (ret < 0) break;      // Error

        ssize_t bytes_read = recv(sock_fd, buffer, sizeof(buffer) - 1, 0);

        if (bytes_read <= 0) {
            if (bytes_read == 0) {
                fmt::print("[TCP Consumer] Connection closed by server\n");
            }
            break;
        }

        buffer[bytes_read] = '\0';
        partial_msg += buffer;

        // Process complete messages (newline delimited)
        size_t pos;
        while ((pos = partial_msg.find('\n')) != std::string::npos) {
            std::string json = partial_msg.substr(0, pos);
            partial_msg.erase(0, pos + 1);

            if (json.empty()) continue;

            int64_t receive_time = get_timestamp_ns();
            int64_t send_time = extract_timestamp(json);
            int64_t latency_ns = receive_time - send_time;

            fmt::print("[{}] Received: {} (latency: {} ns)\n",
                       format_time(),
                       json,
                       latency_ns);

            msg_count++;
        }
    }

    fmt::print("\n[TCP Consumer] Done! Received {} messages\n", msg_count);

    close(sock_fd);
    return 0;
}
