#include <numa.h>
#include <numaif.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#ifndef MPOL_BIND
#define MPOL_BIND 2
#endif
#include <numa.h>
#include <numaif.h>

#include "../common/ring_buffer.h"
#include "../common/MarketMessage_generated.h"
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include "../common/logger.h"
#include <iomanip>
#include <thread>


constexpr size_t RING_CAPACITY = 1024;
constexpr const char* SHM_NAME = "/market_data_shm";
constexpr size_t FIXED_MSG_SIZE = 64;
constexpr size_t SHM_SIZE = sizeof(RingBuffer<uint8_t, RING_CAPACITY>);

int main() {
    
    if (numa_available() < 0) {
        HFT_LOG_ERROR("NUMA not available on this system.");
        return 1;
    }

    int cpu = sched_getcpu();
    if (cpu < 0) {
        HFT_LOG_ERROR("Failed to get current CPU: {}", strerror(errno));
        return 1;
    }
    int node = numa_node_of_cpu(cpu);
    if (node < 0) {
        HFT_LOG_ERROR("Failed to get NUMA node for CPU {}: {}", cpu, strerror(errno));
        return 1;
    }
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


    int shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (shm_fd < 0) {
        HFT_LOG_ERROR("Failed to open shm: {}", strerror(errno));
        return 1;
    }
    void* shm_ptr = mmap(nullptr, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_ptr == MAP_FAILED) {
        HFT_LOG_ERROR("Failed to mmap: {}", strerror(errno));
        close(shm_fd);
        return 1;
    }
    auto* ring = reinterpret_cast<RingBuffer<uint8_t, RING_CAPACITY>*>(shm_ptr);

    std::vector<uint8_t> msg_buf;
    msg_buf.reserve(512); 

    while (true) {
        msg_buf.clear();
        size_t bytes_read = 0;
        while (bytes_read < FIXED_MSG_SIZE) {
            uint8_t byte;
            if (ring->pop(byte)) {
                msg_buf.push_back(byte);
                ++bytes_read;
            } 
            else {
                std::this_thread::yield();
            }
        }
        const MarketMessage* msg = GetMarketMessage(msg_buf.data());
        if (msg) {
            HFT_LOG_INFO("INSTRUMENT={} BID={:.2f} ASK={:.2f} TS={} ",msg->instrument() ? msg->instrument()->str() : "?",msg->bid(), msg->ask(), msg->timestamp_ns());
        }
        std::this_thread::yield();
    }

    munmap(shm_ptr, SHM_SIZE);
    return 0;
}
