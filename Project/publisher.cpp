#include <boost/asio.hpp>
#include <thread>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include "ring_buffer.h"
#include "tcp_server.h"
int main() {
    // SHM
    const char* shm_name = "/market_shm";
    size_t shm_size = sizeof(RingBuffer);
    int shm_fd = shm_open(shm_name, O_CREAT | O_RDWR, 0666);
    if (shm_fd == -1) {
        perror("shm_open");
        return 1;
    }
    if (ftruncate(shm_fd, shm_size) == -1) {
        perror("ftruncate");
        return 1;
    }
    void* ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    RingBuffer* ring = static_cast<RingBuffer*>(ptr);
    // TCP
    boost::asio::io_context ioc;
    TCPServer server(ioc, 8080);
    std::thread t([&ioc]() { ioc.run(); });
    // Generate and push
    int cnt = 0;
    while (true) {
        cnt++;
        Message msg;
        strcpy(msg.instrument, "RELIANCE");
        msg.bid = 2850.25 + cnt * 0.01;
        msg.ask = 2850.75 + cnt * 0.01;
        msg.timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::high_resolution_clock::now().time_since_epoch()).count();
        ring->push(msg);
        std::this_thread::sleep_for(std::chrono::milliseconds(10)); // adjust rate
    }
    t.join();
    return 0;
}