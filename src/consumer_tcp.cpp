#include "common.h"
#include <fmt/core.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

int main() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(TCP_PORT);
    inet_pton(AF_INET, TCP_IP, &addr.sin_addr);

    while (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        sleep(1);
    }

    fmt::print("[TCP Consumer] Connected!\n");
    char buf[1024];
    while (true) {
        int bytes = read(sock, buf, sizeof(buf) - 1);
        if (bytes > 0) {
            buf[bytes] = '\0';
            fmt::print("[TCP] Received: {}", buf);
        }
    }
    return 0;
}