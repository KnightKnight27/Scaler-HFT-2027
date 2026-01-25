#pragma once

#include <cstddef>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdexcept>
#include <string>

namespace market_data {

// Shared memory file name
static constexpr const char* SHM_NAME = "/market_data_shm";

// RAII wrapper for shared memory
class SharedMemory {
public:
    // Create or open shared memory
    // is_creator: true for producer (creates), false for consumer (opens)
    SharedMemory(size_t size, bool is_creator)
        : size_(size), is_creator_(is_creator), ptr_(nullptr), fd_(-1) {

        int flags = is_creator ? (O_CREAT | O_RDWR) : O_RDWR;

        fd_ = ::shm_open(SHM_NAME, flags, 0666);
        if (fd_ == -1) {
            throw std::runtime_error("Failed to open shared memory: " +
                                     std::string(strerror(errno)));
        }

        // Only the creator sets the size
        if (is_creator) {
            if (::ftruncate(fd_, static_cast<off_t>(size_)) == -1) {
                ::close(fd_);
                ::shm_unlink(SHM_NAME);
                throw std::runtime_error("Failed to set shared memory size: " +
                                         std::string(strerror(errno)));
            }
        }

        // Map the shared memory
        ptr_ = ::mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr_ == MAP_FAILED) {
            ::close(fd_);
            if (is_creator) {
                ::shm_unlink(SHM_NAME);
            }
            throw std::runtime_error("Failed to mmap shared memory: " +
                                     std::string(strerror(errno)));
        }
    }

    ~SharedMemory() {
        if (ptr_ && ptr_ != MAP_FAILED) {
            ::munmap(ptr_, size_);
        }
        if (fd_ != -1) {
            ::close(fd_);
        }
        // Only the creator unlinks
        if (is_creator_) {
            ::shm_unlink(SHM_NAME);
        }
    }

    // Non-copyable
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;

    // Get pointer to shared memory
    void* get() { return ptr_; }

    template<typename T>
    T* get_as() { return static_cast<T*>(ptr_); }

private:
    size_t size_;
    bool is_creator_;
    void* ptr_;
    int fd_;
};

} // namespace market_data
