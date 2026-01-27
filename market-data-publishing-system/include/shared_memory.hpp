#pragma once
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>

namespace mds {

class SharedMemory {
public:
    enum Mode { Create, Open };

    SharedMemory(const char* name, size_t size, Mode mode)
        : name_(name), size_(size) {

        int flags = O_RDWR | (mode == Create ? O_CREAT : 0);
        fd_ = shm_open(name, flags, 0666);
        if (fd_ < 0) throw std::runtime_error("shm_open failed");

        if (mode == Create)
            ftruncate(fd_, size);

        ptr_ = mmap(nullptr, size, PROT_READ | PROT_WRITE,
                    MAP_SHARED, fd_, 0);

        if (ptr_ == MAP_FAILED)
            throw std::runtime_error("mmap failed");

        if (mode == Create)
            std::memset(ptr_, 0, size);

        owner_ = (mode == Create);
    }

    ~SharedMemory() {
        munmap(ptr_, size_);
        close(fd_);
        if (owner_) shm_unlink(name_);
    }

    void* data() { return ptr_; }

private:
    const char* name_;
    size_t size_;
    int fd_;
    void* ptr_;
    bool owner_;
};

}
