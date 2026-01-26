#include "ring_buffer.h"
#include <fmt/core.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <chrono>
#include <thread>
#include <ctime>

int main() {
    int fd = shm_open("/market_data_shm", O_RDWR, 0777);
    if (fd == -1) {
        fmt::print("can't open shm. is publisher up?\n");
        return 1;
    }

    void* ptr = mmap(NULL, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    RingBuffer* rb = (RingBuffer*)ptr;

    fmt::print("shm consumer active\n");

    Message m;
    while (true) {
        if (rb->pop(m)) {
            auto now = std::chrono::system_clock::now();
            time_t t = std::chrono::system_clock::to_time_t(now);
            struct tm *lt = localtime(&t);
            
            fmt::print("[{:02d}:{:02d}:{:02d}.{:09d}] {} B={:.2f} A={:.2f}\n",
                       lt->tm_hour, lt->tm_min, lt->tm_sec,
                       m.timestamp_ns % 1000000000ULL,
                       m.instrument, m.bid, m.ask);
        } else {
            std::this_thread::yield();
        }
    }
    return 0;
}
