#include "common.hpp"

#include <fmt/core.h>
#include <fmt/chrono.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <csignal>
#include <vector>
#include <chrono>

volatile std::sig_atomic_t g_running = 1;

void signal_handler(int) {
    g_running = 0;
}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // 1. Connect to TCP Server
    // ---------------------------------------------------------
    int sock = 0;
    struct sockaddr_in serv_addr;

    while (g_running) {
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            perror("socket");
            return 1;
        }

        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(TCP_PORT);
        
        // Convert IPv4 and IPv6 addresses from text to binary form
        if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
            fmt::print(stderr, "Invalid address/ Address not supported \n");
            return 1;
        }

        if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
            // Connection failed, retry
            close(sock);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            // fmt::print("Waiting for server...\n");
            continue;
        }

        break;
    }
    
    if (!g_running) return 0;
    
    fmt::print("Connected to TCP Server.\n");

    // 2. Reading Loop
    // ---------------------------------------------------------
    // We assume line-delimited JSON for simplicity as we send with `\n` in publisher.
    // In a real generic TCP stream, we must handle partial reads and buffering.
    
    std::vector<char> buffer(4096);
    std::string accumulator;

    while (g_running) {
        ssize_t valread = read(sock, buffer.data(), buffer.size());
        if (valread > 0) {
            // Append to accumulator
            accumulator.append(buffer.data(), valread);
            
            // Process lines
            size_t pos = 0;
            while ((pos = accumulator.find('\n')) != std::string::npos) {
                std::string line = accumulator.substr(0, pos);
                accumulator.erase(0, pos + 1);
                
                // Parse? Or just log raw?
                // Requirement: "Logs the received messages with timestamps"
                // Since this is TCP path, we can just print the raw JSON + a receipt timestamp.
                
                auto now = std::chrono::system_clock::now();
                auto secs = std::chrono::time_point_cast<std::chrono::seconds>(now);
                auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count() % 1000000000;
                
                std::time_t t = std::chrono::system_clock::to_time_t(now);
                std::tm tm = *std::localtime(&t);
                
                fmt::print("[{:02}:{:02}:{:02}.{:09}] {}\n", 
                     tm.tm_hour, tm.tm_min, tm.tm_sec, ns, line);
            }

        } else if (valread == 0) {
             // Server closed
             fmt::print("Server closed connection.\n");
             break;
        } else {
             // Error
             if (errno != EAGAIN && errno != EWOULDBLOCK) {
                 perror("read");
                 break;
             }
        }
    }

    close(sock);
    fmt::print("Consumer TCP stopped.\n");
    return 0;
}
