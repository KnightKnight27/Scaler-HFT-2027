#pragma once

#include "message.h"
#include <atomic>
#include <cstddef>
#include <iostream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>

// Configure Buffer Size
constexpr size_t RING_BUFFER_SIZE = 1024;
constexpr const char* SHM_NAME = "/market_data_shm";

struct RingBuffer {
    // Cache-line aligned indices to avoid false sharing
    alignas(64) std::atomic<size_t> write_idx{0};
    alignas(64) std::atomic<size_t> read_idx{0};
    
    // The data buffer
    MarketMessage buffer[RING_BUFFER_SIZE];
};

class ShmWriter {
public:
    ShmWriter() {
        // Open SHM
        shm_fd_ = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
        if (shm_fd_ == -1) {
            throw std::runtime_error(fmt::format("Failed to shm_open (writer): {}", strerror(errno)));
        }
        
        // Truncate to size
        if (ftruncate(shm_fd_, sizeof(RingBuffer)) == -1) {
            throw std::runtime_error(fmt::format("Failed to ftruncate: {}", strerror(errno)));
        }
        
        // Map
        void* ptr = mmap(0, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd_, 0);
        if (ptr == MAP_FAILED) {
            throw std::runtime_error(fmt::format("Failed to mmap (writer): {}", strerror(errno)));
        }
        
        ring_buffer_ = static_cast<RingBuffer*>(ptr);
        ring_buffer_->write_idx.store(0);
        ring_buffer_->read_idx.store(0);
    }
    
    ~ShmWriter() {
        if (ring_buffer_) munmap(ring_buffer_, sizeof(RingBuffer));
        if (shm_fd_ != -1) close(shm_fd_);
        shm_unlink(SHM_NAME);
    }
    
    bool write(const MarketMessage& msg) {
        size_t local_write = ring_buffer_->write_idx.load(std::memory_order_relaxed);
        size_t local_read = ring_buffer_->read_idx.load(std::memory_order_acquire);
        
        size_t next_write = (local_write + 1) % RING_BUFFER_SIZE;
        
        if (next_write == local_read) {
            // Buffer full
            return false;
        }
        
        ring_buffer_->buffer[local_write] = msg;
        ring_buffer_->write_idx.store(next_write, std::memory_order_release);
        return true;
    }

private:
    int shm_fd_ = -1;
    RingBuffer* ring_buffer_ = nullptr;
};

class ShmReader {
public:
    ShmReader() {
        // Wait for SHM to exist (simple retry)
        while (true) {
            shm_fd_ = shm_open(SHM_NAME, O_RDWR, 0666);
            if (shm_fd_ != -1) break;
            usleep(10000); // 10ms
        }
        
        void* ptr = mmap(0, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd_, 0);
        if (ptr == MAP_FAILED) {
            throw std::runtime_error("Failed to mmap (reader)");
        }
        
        ring_buffer_ = static_cast<RingBuffer*>(ptr);
    }
    
    ~ShmReader() {
         if (ring_buffer_) munmap(ring_buffer_, sizeof(RingBuffer));
         if (shm_fd_ != -1) close(shm_fd_);
    }
    
    bool read(MarketMessage& out_msg) {
        size_t local_read = ring_buffer_->read_idx.load(std::memory_order_relaxed);
        size_t local_write = ring_buffer_->write_idx.load(std::memory_order_acquire);
        
        if (local_read == local_write) {
            // Buffer empty
            return false;
        }
        
        out_msg = ring_buffer_->buffer[local_read];
        
        size_t next_read = (local_read + 1) % RING_BUFFER_SIZE;
        ring_buffer_->read_idx.store(next_read, std::memory_order_release);
        return true;
    }

private:
    int shm_fd_ = -1;
    RingBuffer* ring_buffer_ = nullptr;
};
