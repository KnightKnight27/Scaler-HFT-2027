#include <numa.h>
#include <numaif.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#ifndef MPOL_BIND
#define MPOL_BIND 2
#endif

#include "../common/ring_buffer.h"
#include "../publisher/data_generator.hpp"
#include "../common/MarketMessage_generated.h"


#include <boost/asio/ip/tcp.hpp>
#include <flatbuffers/flatbuffers.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include "../common/logger.h"
#include <thread>



constexpr size_t RING_CAPACITY = 1024;
constexpr char SHM_NAME[] = "/market_data_shm";
constexpr uint16_t TCP_PORT = 9000;
constexpr size_t FIXED_MSG_SIZE = 64;
constexpr size_t SHM_SIZE = sizeof(RingBuffer<uint8_t, RING_CAPACITY>);



int main() {

    if (numa_available() < 0) {
        HFT_LOG_ERROR("NUMA not available on this system.");
        return 1;
    }
    int node = 0;
    struct bitmask* cpus = numa_allocate_cpumask();
    numa_node_to_cpus(node, cpus);
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    for (int i = 0; i < cpus->size; ++i) {
        if (numa_bitmask_isbitset(cpus, i)) {
            CPU_SET(i, &cpuset);
        }
    }
    sched_setaffinity(0, sizeof(cpu_set_t), &cpuset);
    numa_free_cpumask(cpus);

    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd < 0) {
        HFT_LOG_ERROR("Failed to open shm: {}", strerror(errno));
        return 1;
    }
    if (ftruncate(shm_fd, SHM_SIZE) < 0) {
        HFT_LOG_ERROR("Failed to resize shm: {}", strerror(errno));
        return 1;
    }
    void* shm_ptr = mmap(nullptr, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_ptr == MAP_FAILED) {
        HFT_LOG_ERROR("Failed to mmap: {} (size: {}, flags: MAP_SHARED)", strerror(errno), SHM_SIZE);
        return 1;
    }
    // NUMA-bind the shared memory region to node 0
    unsigned long nodemask = 1UL << node;
    long mbind_ret = mbind(shm_ptr, SHM_SIZE, MPOL_BIND, &nodemask, sizeof(nodemask)*8, 0);
    if (mbind_ret != 0) {
        HFT_LOG_ERROR("mbind failed: {}", strerror(errno));
    }
    auto* ring = new (shm_ptr) RingBuffer<uint8_t, RING_CAPACITY>();


    boost::asio::io_context io_ctx;
    boost::asio::ip::tcp::acceptor acceptor(io_ctx, {boost::asio::ip::tcp::v4(), TCP_PORT});
    boost::asio::ip::tcp::socket socket(io_ctx);
    acceptor.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
    HFT_LOG_INFO("Waiting for consumer to connect on TCP: 127.0.0.1:{}", TCP_PORT);
    acceptor.listen();
    acceptor.accept(socket);
    socket.set_option(boost::asio::ip::tcp::no_delay(true));
    socket.non_blocking(true);
    HFT_LOG_INFO("Consumer connected on TCP");

    TscClock clock;
    DataGenerator generator;
    flatbuffers::FlatBufferBuilder builder(256);

    while (true) {
        builder.Clear();
        auto msg_offset = generator.generate(builder, clock);
        builder.Finish(msg_offset);
        uint8_t* fbbuf = builder.GetBufferPointer();
        size_t fblen = builder.GetSize();

        for (size_t i = 0; i < FIXED_MSG_SIZE; ++i) {
            uint8_t byte = (i < fblen) ? fbbuf[i] : 0;
            while (!ring->push(byte)) {
                std::this_thread::yield();
            }
        }

        if (!socket.is_open()) {
            continue;
        }

        uint32_t msg_size = static_cast<uint32_t>(fblen);
        std::array<boost::asio::const_buffer, 2> bufs = {
            boost::asio::buffer(&msg_size, sizeof(msg_size)),
            boost::asio::buffer(fbbuf, fblen)
        };
        boost::system::error_code ec;
        size_t sent = socket.write_some(bufs, ec);
        if (ec) {
            if (ec == boost::asio::error::would_block || ec == boost::asio::error::try_again) {
                continue;
            }
            HFT_LOG_ERROR("TCP write error: {}", ec.message());
            break;
        }
    }

    munmap(shm_ptr, SHM_SIZE);
    shm_unlink(SHM_NAME);
    return 0;
}
