#pragma once

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include "ring_buffer.hpp"

namespace mds {

constexpr const char* SHM_NAME = "/market_data_shm";

inline RingBuffer* create_shared_memory() {
    shm_unlink(SHM_NAME);

    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (fd == -1) {
        return nullptr;
    }

    if (ftruncate(fd, sizeof(RingBuffer)) == -1) {
        close(fd);
        return nullptr;
    }

    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (ptr == MAP_FAILED) {
        return nullptr;
    }

    RingBuffer* rb = static_cast<RingBuffer*>(ptr);
    rb->init();
    return rb;
}

inline RingBuffer* attach_shared_memory() {
    int fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (fd == -1) {
        return nullptr;
    }

    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (ptr == MAP_FAILED) {
        return nullptr;
    }

    return static_cast<RingBuffer*>(ptr);
}

inline void detach_shared_memory(RingBuffer* rb) {
    if (rb) {
        munmap(rb, sizeof(RingBuffer));
    }
}

inline void destroy_shared_memory() {
    shm_unlink(SHM_NAME);
}

}
