#include <boost/asio.hpp>
#include <thread>
#include "MarketDataJson.h"
#include "SpscRing.h"
#include "TcpServer.h"
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

int main() {
    // 1. Create SHM
    const char* shm_name = "/md_shm";
    int fd = shm_open(shm_name, O_CREAT | O_RDWR, 0666);
    ftruncate(fd, sizeof(SpscRing));
    void* ptr = mmap(nullptr, sizeof(SpscRing), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    auto* ring = reinterpret_cast<SpscRing*>(ptr);

    // 2. TCP Server
    boost::asio::io_context io;
    TcpServer tcp(io, 9000);

    // 3. Start publisher thread
    std::thread pub_thread([&]{
        MarketDataJson md;
        uint64_t seq = 0;
        while (true) {
            md.generate(seq++);
            ring->push(md.buf, md.len);
            tcp.broadcast(md.buf, md.len);
        }
    });

    io.run();
    pub_thread.join();
}
