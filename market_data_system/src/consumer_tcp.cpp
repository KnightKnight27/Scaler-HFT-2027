// Process C - TCP Consumer
#include "market_data.h"
#include "cpu_affinity.h"
#include <fmt/core.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <csignal>
#include <ctime>
#include <string>

volatile sig_atomic_t running = 1;
void signal_handler(int) { running = 0; }

std::string get_time_string() {
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    tm tm_buf;
    localtime_r(&ts.tv_sec, &tm_buf);
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%09ld",
        tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec, ts.tv_nsec);
    return buf;
}

int main() {
    pin_to_cpu(2);

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(TCP_PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);

    // Connect to publisher
    int sock = -1;
    while (running && sock == -1) {
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (connect(sock, (sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
            close(sock);
            sock = -1;
            fmt::print("Waiting for publisher...\n");
            usleep(500000);
        }
    }
    if (!running) return 0;

    int opt = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    fmt::print("TCP Consumer connected to 127.0.0.1:{}\n", TCP_PORT);

    char buffer[4096];
    char line[512];
    int line_pos = 0;
    unsigned long count = 0;

    while (running) {
        int n = read(sock, buffer, sizeof(buffer));
        if (n <= 0) break;

        // Process byte by byte
        for (int i = 0; i < n; i++) {
            if (buffer[i] == '\n') {
                line[line_pos] = '\0';
                count++;

                if (count % 1000 == 0) {
                    fmt::print("[{}] {}\n", get_time_string(), line);
                }
                line_pos = 0;
            } else if (line_pos < 511) {
                line[line_pos++] = buffer[i];
            }
        }
    }

    fmt::print("\n=== Stats ===\n");
    fmt::print("Messages received: {}\n", count);

    close(sock);
    return 0;
}
