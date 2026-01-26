#pragma once

#include "common.hpp"
#include <string>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

class ShmWrapper {
public:
    ShmWrapper(const std::string& name, size_t size, bool create) : name_(name), size_(size), is_creator_(create) {
#ifdef _WIN32
        if (create) {
            hMapFile = CreateFileMappingA(
                INVALID_HANDLE_VALUE,    // use paging file
                NULL,                    // default security
                PAGE_READWRITE,          // read/write access
                0,                       // maximum object size (high-order DWORD)
                (DWORD)size,             // maximum object size (low-order DWORD)
                name.c_str());           // name of mapping object
        } else {
            hMapFile = OpenFileMappingA(
                FILE_MAP_ALL_ACCESS,   // read/write access
                FALSE,                 // do not inherit the name
                name.c_str());         // name of mapping object
        }

        if (hMapFile == NULL) {
            throw std::system_error(GetLastError(), std::system_category(), "Could not open file mapping object");
        }

        ptr_ = MapViewOfFile(hMapFile,   // handle to map object
            FILE_MAP_ALL_ACCESS, // read/write permission
            0,
            0,
            size);

        if (ptr_ == NULL) {
            CloseHandle(hMapFile);
            throw std::system_error(GetLastError(), std::system_category(), "Could not map view of file");
        }
        
        // Zero out memory if creator
        if (create) {
            std::memset(ptr_, 0, size);
        }

#else
        std::string param_name = "/" + name;
        int fd;
        if (create) {
            fd = shm_open(param_name.c_str(), O_CREAT | O_RDWR, 0666);
            if (fd == -1) throw std::system_error(errno, std::generic_category(), "shm_open failed");
            if (ftruncate(fd, size) == -1) throw std::system_error(errno, std::generic_category(), "ftruncate failed");
        } else {
            fd = shm_open(param_name.c_str(), O_RDWR, 0666);
            if (fd == -1) throw std::system_error(errno, std::generic_category(), "shm_open failed");
        }

        ptr_ = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (ptr_ == MAP_FAILED) {
            close(fd);
            throw std::system_error(errno, std::generic_category(), "mmap failed");
        }
        close(fd); // Can close fd after mmap
        
        // Zero out if creator (OS usually does this for new pages, but good to be explicit for re-runs without unlink)
        if (create) {
             std::memset(ptr_, 0, size);
        }
#endif
    }

    ~ShmWrapper() {
#ifdef _WIN32
        UnmapViewOfFile(ptr_);
        CloseHandle(hMapFile);
#else
        munmap(ptr_, size_);
        if (is_creator_) {
            std::string param_name = "/" + name_;
            shm_unlink(param_name.c_str());
        }
#endif
    }

    void* get_address() const { return ptr_; }

private:
    std::string name_;
    size_t size_;
    bool is_creator_;
    void* ptr_;
#ifdef _WIN32
    HANDLE hMapFile;
#endif
};
