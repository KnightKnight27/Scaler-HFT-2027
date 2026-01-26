#pragma once

#include "message.h"
#include <atomic>
#include <cstddef>
#include <cstring>
#include <string>
#include <stdexcept>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

static constexpr size_t RING_BUFFER_SIZE = 1024;  // Power of 2 for efficient modulo

// Lock-free SPSC Ring Buffer with cache-line padding
struct RingBuffer {
    // Cache-line aligned indices to avoid false sharing
    alignas(64) std::atomic<size_t> write_idx{0};
    alignas(64) std::atomic<size_t> read_idx{0};
    
    // Message buffer
    Message buffer[RING_BUFFER_SIZE];
    
    // Producer: Try to push a message
    // Returns true if successful, false if buffer is full
    bool push(const Message& msg) {
        size_t write = write_idx.load(std::memory_order_relaxed);
        size_t read = read_idx.load(std::memory_order_acquire);
        
        size_t next_write = (write + 1) % RING_BUFFER_SIZE;
        
        // Check if buffer is full
        if (next_write == read) {
            return false;  // Buffer full
        }
        
        // Write the message
        buffer[write] = msg;
        
        // Update write index with release semantics
        write_idx.store(next_write, std::memory_order_release);
        return true;
    }
    
    // Consumer: Try to pop a message
    // Returns true if successful, false if buffer is empty
    bool pop(Message& msg) {
        size_t read = read_idx.load(std::memory_order_relaxed);
        size_t write = write_idx.load(std::memory_order_acquire);
        
        // Check if buffer is empty
        if (read == write) {
            return false;  // Buffer empty
        }
        
        // Read the message
        msg = buffer[read];
        
        // Update read index with release semantics
        size_t next_read = (read + 1) % RING_BUFFER_SIZE;
        read_idx.store(next_read, std::memory_order_release);
        return true;
    }
    
    bool empty() const {
        return read_idx.load(std::memory_order_acquire) == 
               write_idx.load(std::memory_order_acquire);
    }
    
    bool full() const {
        size_t write = write_idx.load(std::memory_order_acquire);
        size_t read = read_idx.load(std::memory_order_acquire);
        return ((write + 1) % RING_BUFFER_SIZE) == read;
    }
    
    size_t size() const {
        size_t write = write_idx.load(std::memory_order_acquire);
        size_t read = read_idx.load(std::memory_order_acquire);
        return (write + RING_BUFFER_SIZE - read) % RING_BUFFER_SIZE;
    }
};

// Shared Memory Manager
class SharedMemoryManager {
public:
    SharedMemoryManager(const std::string& shm_name, bool create) 
        : shm_name_(shm_name), fd_(-1), ring_buffer_(nullptr), is_creator_(create) {
        if (create) {
            create_shm();
        } else {
            open_shm();
        }
    }
    
    ~SharedMemoryManager() {
        cleanup();
    }
    
    RingBuffer* get_ring_buffer() const {
        return ring_buffer_;
    }
    
private:
    void create_shm() {
        // Remove any stale shared memory segment first
        shm_unlink(shm_name_.c_str());
        fd_ = shm_open(shm_name_.c_str(), O_CREAT | O_RDWR, 0666);
        if (fd_ == -1) {
            throw std::runtime_error("Failed to create shared memory");
        }
        
        size_t shm_size = sizeof(RingBuffer);
        if (ftruncate(fd_, shm_size) == -1) {
            close(fd_);
            shm_unlink(shm_name_.c_str());
            throw std::runtime_error("Failed to truncate shared memory");
        }
        
        void* ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr == MAP_FAILED) {
            close(fd_);
            shm_unlink(shm_name_.c_str());
            throw std::runtime_error("Failed to mmap shared memory");
        }
        
        ring_buffer_ = new (ptr) RingBuffer();
    }
    
    void open_shm() {
        fd_ = shm_open(shm_name_.c_str(), O_RDWR, 0666);
        if (fd_ == -1) {
            throw std::runtime_error("Failed to open shared memory");
        }
        
        size_t shm_size = sizeof(RingBuffer);
        void* ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr == MAP_FAILED) {
            close(fd_);
            throw std::runtime_error("Failed to mmap shared memory");
        }
        
        ring_buffer_ = reinterpret_cast<RingBuffer*>(ptr);
    }
    
    void cleanup() {
        if (ring_buffer_) {
            void* ptr = ring_buffer_;
            munmap(ptr, sizeof(RingBuffer));
        }
        if (fd_ != -1) {
            close(fd_);
        }
        // Only unlink if we created it
        if (is_creator_) {
            shm_unlink(shm_name_.c_str());
        }
    }
    
    std::string shm_name_;
    int fd_;
    RingBuffer* ring_buffer_;
    bool is_creator_;
};
