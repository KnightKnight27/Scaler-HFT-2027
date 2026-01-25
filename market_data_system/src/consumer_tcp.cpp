#include "common.h"
#include <fmt/core.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <csignal>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

volatile sig_atomic_t g_running = 1;
void signal_handler(int) { g_running = 0; }

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    int sock = -1;
    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(TCP_PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);

    // Retry connection
    while (g_running && sock == -1) {
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (connect(sock, (sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
            close(sock);
            sock = -1;
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }
    if (!g_running) return 0;

    int opt = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
    fmt::print("TCP Consumer connected.\n");

    std::vector<char> buffer(4096);
    std::string accum;

    while (g_running) {
        ssize_t n = read(sock, buffer.data(), buffer.size());
        if (n <= 0) {
            if (n == 0) fmt::print("Server closed.\n");
            break;
        }

        accum.append(buffer.data(), n);

        // Get receive timestamp
        timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        time_t secs = ts.tv_sec;
        long ns = ts.tv_nsec;
        tm tm_buf;
        localtime_r(&secs, &tm_buf);

        size_t pos;
        while ((pos = accum.find('\n')) != std::string::npos) {
            std::string line = accum.substr(0, pos);
            accum.erase(0, pos + 1);
            fmt::print("[{:02}:{:02}:{:02}.{:09}] {}\n",
                tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec, ns, line);
        }
    }

    close(sock);
    fmt::print("TCP Consumer stopped.\n");
    return 0;
}
