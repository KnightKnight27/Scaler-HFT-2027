#include <iostream>
#include <thread>
#include <chrono>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <cstring>
#include <random>
#include <vector>
#include <atomic>
#ifdef __linux__
#include <pthread.h>
#include <sched.h>
#endif

struct Data {
    char symbol[16];
    double bid;
    double ask;
    uint64_t timestamp;
    uint32_t seq;
};

struct Buffer {
    std::atomic<int> write_pos;
    std::atomic<int> read_pos;
    Data data[1000];
};

class Publisher {
private:
    int server_fd;
    Buffer* buffer;
    uint32_t seq;
    std::vector<int> clients;

public:
    Publisher() {
    seq = 0;
    setup_memory();
    setup_server();
#ifdef __linux__
    // pin process to cpu 0 if possible (best-effort)
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(0, &cpuset);
    sched_setaffinity(0, sizeof(cpuset), &cpuset);
#endif
    }
    
    void run() {
        std::cout << "Publisher started" << std::endl;
        
        std::thread tcp_thread(&Publisher::handle_clients, this);
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> price(2800.0, 2900.0);
        
        while (true) {
            Data d;
            strcpy(d.symbol, "RELIANCE");
            d.bid = price(gen);
            d.ask = d.bid + 0.25;
            d.timestamp = get_time();
            d.seq = ++seq;
            
            write_to_buffer(d);
            send_to_tcp(d);
            
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        tcp_thread.join();
    }
    
private:
    void setup_memory() {
        int fd = shm_open("/data", O_CREAT | O_RDWR, 0666);
        ftruncate(fd, sizeof(Buffer));
        buffer = (Buffer*)mmap(0, sizeof(Buffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        buffer->write_pos.store(0, std::memory_order_relaxed);
        buffer->read_pos.store(0, std::memory_order_relaxed);
    }
    
    void setup_server() {
        server_fd = socket(AF_INET, SOCK_STREAM, 0);
        int opt = 1;
        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        
        sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(8080);
        
        bind(server_fd, (sockaddr*)&addr, sizeof(addr));
        listen(server_fd, 5);
    }
    
    uint64_t get_time() {
        auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
    }
    
    void write_to_buffer(const Data& d) {
        int pos = buffer->write_pos.load(std::memory_order_relaxed);
        int next = (pos + 1) % 1000;

        int read_pos = buffer->read_pos.load(std::memory_order_acquire);
        if (next != read_pos) {
            buffer->data[pos] = d;
            buffer->write_pos.store(next, std::memory_order_release);
        }
    }
    
    void send_to_tcp(const Data& d) {
        char json[256];
        snprintf(json, sizeof(json), "{\"instrument\":\"%s\",\"bid\":%.2f,\"ask\":%.2f,\"timestamp_ns\":%llu}\n",
                d.symbol, d.bid, d.ask, d.timestamp);
        
        for (auto it = clients.begin(); it != clients.end();) {
            if (send(*it, json, strlen(json), 0) == -1) {
                close(*it);
                it = clients.erase(it);
            } else {
                ++it;
            }
        }
    }
    
    void handle_clients() {
        while (true) {
            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(server_fd, &fds);
            
            struct timeval timeout;
            timeout.tv_sec = 0;
            timeout.tv_usec = 10000;
            
            if (select(server_fd + 1, &fds, NULL, NULL, &timeout) > 0) {
                if (FD_ISSET(server_fd, &fds)) {
                    int client = accept(server_fd, NULL, NULL);
                    if (client >= 0) {
                        // disable Nagle on client socket for lower latency
                        int flag = 1;
                        setsockopt(client, IPPROTO_TCP, TCP_NODELAY, (char*)&flag, sizeof(flag));
                        // make client socket non-blocking (best-effort)
                        fcntl(client, F_SETFL, O_NONBLOCK);

                        clients.push_back(client);
                        std::cout << "Client connected" << std::endl;
                    }
                }
            }
        }
    }
};

int main() {
    Publisher p;
    p.run();
    return 0;
}