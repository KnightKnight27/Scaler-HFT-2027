#ifndef SHM_UTILS_HPP
#define SHM_UTILS_HPP

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <string>
#include <stdexcept>

inline void* create_shm(const std::string& name, size_t size) {
    int fd = shm_open(name.c_str(), O_CREAT | O_RDWR, 0666);
    if (fd == -1) {
        throw std::runtime_error("shm_open failed");
    }
    if (ftruncate(fd, size) == -1) {
        throw std::runtime_error("ftruncate failed");
    }
    void* ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        throw std::runtime_error("mmap failed");
    }
    close(fd);
    return ptr;
}

inline void* get_shm(const std::string& name, size_t size) {
    int fd = shm_open(name.c_str(), O_RDWR, 0666);
    if (fd == -1) {
        throw std::runtime_error("shm_open failed");
    }
    void* ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        throw std::runtime_error("mmap failed");
    }
    close(fd);
    return ptr;
}

inline void unlink_shm(const std::string& name) {
    shm_unlink(name.c_str());
}

#endif // SHM_UTILS_HPP
