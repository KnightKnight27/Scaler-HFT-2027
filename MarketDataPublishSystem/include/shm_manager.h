#pragma once
#include "ring_buffer.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdexcept>
#include <new>

constexpr const char* SHM_NAME = "/scaler_hft_shm";

class ShmManager {
public:
    static RingBuffer* get_shm(bool is_producer) {
        int flags = O_RDWR;
        if (is_producer) flags |= O_CREAT;

        int shm_fd = shm_open(SHM_NAME, flags, 0666);
        if (shm_fd == -1) {
            if (!is_producer) return nullptr;
            throw std::runtime_error("Failed to open SHM");
        }

        if (is_producer) {
            if (ftruncate(shm_fd, sizeof(RingBuffer)) == -1)
                throw std::runtime_error("ftruncate failed");
        }

        void* ptr = mmap(0, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
        if (ptr == MAP_FAILED) throw std::runtime_error("mmap failed");

        if (is_producer) {
            return new (ptr) RingBuffer();
        } else {
            return static_cast<RingBuffer*>(ptr);
        }
    }
};