#include <iostream>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <chrono>
#include <thread>

struct Data {
    char symbol[16];
    double bid;
    double ask;
    uint64_t timestamp;
    uint32_t seq;
};

struct Buffer {
    int write_pos;
    int read_pos;
    Data data[1000];
};

class Consumer {
private:
    Buffer* buffer;

public:
    Consumer() {
        int fd = shm_open("/data", O_RDONLY, 0666);
        buffer = (Buffer*)mmap(0, sizeof(Buffer), PROT_READ, MAP_SHARED, fd, 0);
        close(fd);
    }
    
    void run() {
        std::cout << "SHM consumer started" << std::endl;
        
        int last_pos = buffer->read_pos;
        uint64_t count = 0;
        
        while (true) {
            int write_pos = buffer->write_pos;
            
            while (last_pos != write_pos) {
                Data d = buffer->data[last_pos];
                last_pos = (last_pos + 1) % 1000;
                
                uint64_t now = get_time();
                uint64_t latency = now - d.timestamp;
                
                count++;
                if (count % 100 == 0) {
                    std::cout << "SHM: " << count << " msgs" << std::endl;
                }
                
                printf("[SHM] %s %.2f/%.2f seq=%u lat=%lluns\n", 
                       d.symbol, d.bid, d.ask, d.seq, latency);
            }
            
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    }
    
private:
    uint64_t get_time() {
        auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
    }
};

int main() {
    Consumer c;
    c.run();
    return 0;
}