#pragma once
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstdio>

template<typename T>
T* create_shared_memory(const char* name) {
    int fd = shm_open(name, O_CREAT | O_RDWR, 0666);
    if (fd < 0) { perror("shm_open"); return nullptr; }

    if (ftruncate(fd, sizeof(T)) != 0) { perror("ftruncate"); return nullptr; }

    void* ptr = mmap(nullptr, sizeof(T), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) { perror("mmap"); return nullptr; }

    close(fd);
    return reinterpret_cast<T*>(ptr);
}

template<typename T>
T* open_shared_memory(const char* name) {
    int fd = shm_open(name, O_RDWR, 0666);
    if (fd < 0) { perror("shm_open"); return nullptr; }

    void* ptr = mmap(nullptr, sizeof(T), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) { perror("mmap"); return nullptr; }

    close(fd);
    return reinterpret_cast<T*>(ptr);
}
