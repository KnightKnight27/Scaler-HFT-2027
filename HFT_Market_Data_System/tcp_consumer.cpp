#include <iostream>
#include <string>
#include <chrono>
#include <thread>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <regex>

class TcpConsumer {
private:
    int sock;

public:
    TcpConsumer() : sock(-1) {}
    
    ~TcpConsumer() {
        if (sock != -1) close(sock);
    }
    
    void run() {
        std::cout << "TCP consumer started" << std::endl;
        
        while (true) {
            if (!connect_to_server()) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                continue;
            }
            
            std::cout << "Connected" << std::endl;
            read_data();
        }
    }
    
private:
    bool connect_to_server() {
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) return false;
        
        sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_port = htons(8080);
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        
        if (connect(sock, (sockaddr*)&addr, sizeof(addr)) < 0) {
            close(sock);
            sock = -1;
            return false;
        }
        
        return true;
    }
    
    void read_data() {
        char buf[1024];
        std::string leftover;
        uint64_t count = 0;
        
        while (true) {
            int bytes = recv(sock, buf, sizeof(buf) - 1, 0);
            if (bytes <= 0) {
                std::cout << "Connection lost" << std::endl;
                close(sock);
                sock = -1;
                break;
            }
            
            buf[bytes] = '\0';
            std::string data = leftover + std::string(buf);
            
            size_t pos = 0;
            while ((pos = data.find('\n')) != std::string::npos) {
                std::string line = data.substr(0, pos);
                data.erase(0, pos + 1);
                
                if (!line.empty()) {
                    process_msg(line, count);
                }
            }
            leftover = data;
        }
    }
    
    void process_msg(const std::string& json, uint64_t& count) {
        uint64_t now = get_time();
        
        std::regex sym_regex("\"symbol\":\"([^\"]+)\"");
        std::regex bid_regex("\"bid\":([0-9.]+)");
        std::regex ask_regex("\"ask\":([0-9.]+)");
        std::regex ts_regex("\"timestamp\":([0-9]+)");
        std::regex seq_regex("\"seq\":([0-9]+)");
        
        std::smatch match;
        
        std::string symbol;
        double bid = 0, ask = 0;
        uint64_t timestamp = 0;
        uint32_t seq = 0;
        
        if (std::regex_search(json, match, sym_regex)) symbol = match[1];
        if (std::regex_search(json, match, bid_regex)) bid = std::stod(match[1]);
        if (std::regex_search(json, match, ask_regex)) ask = std::stod(match[1]);
        if (std::regex_search(json, match, ts_regex)) timestamp = std::stoull(match[1]);
        if (std::regex_search(json, match, seq_regex)) seq = std::stoul(match[1]);
        
        uint64_t latency = now - timestamp;
        
        count++;
        if (count % 100 == 0) {
            std::cout << "TCP: " << count << " msgs" << std::endl;
        }
        
        printf("[TCP] %s %.2f/%.2f seq=%u lat=%lluns\n", 
               symbol.c_str(), bid, ask, seq, latency);
    }
    
    uint64_t get_time() {
        auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
    }
};

int main() {
    TcpConsumer c;
    c.run();
    return 0;
}