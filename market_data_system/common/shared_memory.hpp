#pragma once
#include <cstddef>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdexcept>
#include <cstring>

namespace market_data {

static constexpr const char* SHM_NAME = "/market_data_shm";

class SharedMemory {
public:
    SharedMemory(size_t size, bool is_creator) : size_(size), is_creator_(is_creator) {
        fd_ = ::shm_open(SHM_NAME, is_creator ? (O_CREAT | O_RDWR) : O_RDWR, 0666);
        if (fd_ == -1) throw std::runtime_error("shm_open failed: " + std::string(strerror(errno)));
        if (is_creator && ::ftruncate(fd_, static_cast<off_t>(size_)) == -1) {
            ::close(fd_); ::shm_unlink(SHM_NAME);
            throw std::runtime_error("ftruncate failed");
        }
        ptr_ = ::mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr_ == MAP_FAILED) {
            ::close(fd_); if (is_creator) ::shm_unlink(SHM_NAME);
            throw std::runtime_error("mmap failed");
        }
    }

    ~SharedMemory() {
        if (ptr_ && ptr_ != MAP_FAILED) ::munmap(ptr_, size_);
        if (fd_ != -1) ::close(fd_);
        if (is_creator_) ::shm_unlink(SHM_NAME);
    }

    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;
    void* get() { return ptr_; }
    template<typename T> T* get_as() { return static_cast<T*>(ptr_); }

private:
    size_t size_;
    bool is_creator_;
    void* ptr_ = nullptr;
    int fd_ = -1;
};

} // namespace market_data
