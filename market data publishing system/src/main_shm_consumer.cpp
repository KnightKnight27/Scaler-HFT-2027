#include "SpscRing.h"
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <fmt/core.h>
#include <chrono>

int main() {
    const char* shm_name = "/md_shm";
    int fd = shm_open(shm_name, O_RDWR, 0666);
    void* ptr = mmap(nullptr, sizeof(SpscRing), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    auto* ring = reinterpret_cast<SpscRing*>(ptr);

    char buf[SLOT_SIZE];
    size_t len;
    while (true) {
        if (ring->pop(buf, len)) {
            auto now_ns = std::chrono::high_resolution_clock::now().time_since_epoch().count();
            fmt::print("[{}] {}\n", now_ns, buf);
        }
    }
}
