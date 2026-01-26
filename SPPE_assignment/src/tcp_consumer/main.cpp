#include <thread>
#include <vector>
#include <cstring>

#include <boost/asio/ip/tcp.hpp>
#include <fmt/format.h>
#include <nlohmann/json.hpp>

#include "../common/tsc_clock.h"

constexpr char SERVER_ADDR[] = "127.0.0.1";
constexpr uint16_t SERVER_PORT = 9000;

int main() {
    fmt::print("[TCP Consumer] Starting...\n");

    boost::asio::io_context ioContext;
    boost::asio::ip::tcp::socket tcpSocket(ioContext);
    boost::asio::ip::tcp::endpoint serverEndpoint(boost::asio::ip::make_address(SERVER_ADDR), SERVER_PORT);
    boost::system::error_code errorCode;

    // Connect with retry
    fmt::print("[TCP Consumer] Connecting to {}:{}...\n", SERVER_ADDR, SERVER_PORT);
    while (true) {
        tcpSocket.connect(serverEndpoint, errorCode);
        if (!errorCode) {
            fmt::print("[TCP Consumer] Connected!\n");
            break;
        }
        fmt::print("[TCP Consumer] Connection failed: {}. Retrying...\n", errorCode.message());
        std::this_thread::sleep_for(std::chrono::seconds(1));
        tcpSocket.close();
        tcpSocket = boost::asio::ip::tcp::socket(ioContext);
    }
    tcpSocket.set_option(boost::asio::ip::tcp::no_delay(true));
    tcpSocket.non_blocking(true);

    std::vector<uint8_t> receiveBuffer;
    receiveBuffer.reserve(4096);
    uint64_t receivedMessageCount = 0;

    while (true) {
        uint8_t temporaryBuffer[1024];
        size_t bytesRead = 0;

        while (bytesRead == 0) {
            bytesRead = tcpSocket.read_some(boost::asio::buffer(temporaryBuffer, sizeof(temporaryBuffer)), errorCode);
            if (errorCode == boost::asio::error::would_block || errorCode == boost::asio::error::try_again) {
                std::this_thread::yield();
                continue;
            }
            if (errorCode) {
                fmt::print("[TCP Consumer] Read error: {}\n", errorCode.message());
                return 1;
            }
        }

        receiveBuffer.insert(receiveBuffer.end(), temporaryBuffer, temporaryBuffer + bytesRead);

        // Parse messages
        while (receiveBuffer.size() >= sizeof(uint32_t)) {
            uint32_t messageSize = 0;
            std::memcpy(&messageSize, receiveBuffer.data(), sizeof(uint32_t));

            if (receiveBuffer.size() < sizeof(uint32_t) + messageSize) {
                break;
            }

            try {
                std::string jsonString(receiveBuffer.begin() + sizeof(uint32_t),
                                       receiveBuffer.begin() + sizeof(uint32_t) + messageSize);
                auto parsedMessage = nlohmann::json::parse(jsonString);

                std::string formattedTimestamp = TscClock::formatNanoseconds(parsedMessage["timestamp_ns"].get<uint64_t>());
                fmt::print("[TCP] {} {} BID={:.2f} ASK={:.2f}\n",
                           formattedTimestamp,
                           parsedMessage["instrument"].get<std::string>(),
                           parsedMessage["bid"].get<double>(),
                           parsedMessage["ask"].get<double>());
            } catch (const std::exception& exception) {
                fmt::print("[TCP Consumer] Parse error: {}\n", exception.what());
            }

            receiveBuffer.erase(receiveBuffer.begin(), receiveBuffer.begin() + sizeof(uint32_t) + messageSize);
            ++receivedMessageCount;

            if (receivedMessageCount % 10000 == 0) {
                fmt::print("[TCP Consumer] Received {} messages\n", receivedMessageCount);
            }
        }
    }

    return 0;
}
