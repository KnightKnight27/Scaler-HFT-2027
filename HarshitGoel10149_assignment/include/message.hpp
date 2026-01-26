#pragma once
#include "defs.hpp"
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

// Custom low-latency number parsing (no library calls in hot path)
namespace fast_parse
{

    // Fast unsigned integer parser (no validation, assumes valid input)
    FORCE_INLINE HOT_CODE uint64_t parse_uint64(const char *s) noexcept
    {
        uint64_t result = 0;
        while (*s >= '0' && *s <= '9')
        {
            result = result * 10 + (*s - '0');
            ++s;
        }
        return result;
    }

    // Fast unsigned 32-bit parser
    FORCE_INLINE HOT_CODE uint32_t parse_uint32(const char *s) noexcept
    {
        uint32_t result = 0;
        while (*s >= '0' && *s <= '9')
        {
            result = result * 10 + (*s - '0');
            ++s;
        }
        return result;
    }

    // Fast double parser (handles format: digits.digits)
    // Optimized for market data prices with 2-6 decimal places
    FORCE_INLINE HOT_CODE double parse_double(const char *s) noexcept
    {
        double result = 0.0;
        bool negative = false;

        // Handle negative
        if (*s == '-')
        {
            negative = true;
            ++s;
        }

        // Parse integer part
        while (*s >= '0' && *s <= '9')
        {
            result = result * 10.0 + (*s - '0');
            ++s;
        }

        // Parse decimal part
        if (*s == '.')
        {
            ++s;
            double divisor = 10.0;
            while (*s >= '0' && *s <= '9')
            {
                result += (*s - '0') / divisor;
                divisor *= 10.0;
                ++s;
            }
        }

        return negative ? -result : result;
    }

    // Fast string search (branchless-ish for short patterns)
    FORCE_INLINE HOT_CODE const char *fast_find(const char *haystack, const char *needle, size_t needle_len) noexcept
    {
        while (*haystack)
        {
            if (memcmp(haystack, needle, needle_len) == 0)
            {
                return haystack;
            }
            ++haystack;
        }
        return nullptr;
    }

    // Fast integer to string conversion (returns pointer to end)
    FORCE_INLINE HOT_CODE char *uint64_to_str(char *buf, uint64_t val) noexcept
    {
        // Handle 0 specially
        if (val == 0)
        {
            *buf++ = '0';
            return buf;
        }

        // Build string in reverse
        char tmp[20];
        int i = 0;
        while (val > 0)
        {
            tmp[i++] = '0' + (val % 10);
            val /= 10;
        }
        // Copy in reverse order
        while (i > 0)
        {
            *buf++ = tmp[--i];
        }
        return buf;
    }

    FORCE_INLINE HOT_CODE char *uint32_to_str(char *buf, uint32_t val) noexcept
    {
        return uint64_to_str(buf, static_cast<uint64_t>(val));
    }

    // Fast double to string (2 decimal places, for prices)
    FORCE_INLINE HOT_CODE char *double_to_str(char *buf, double val) noexcept
    {
        if (val < 0)
        {
            *buf++ = '-';
            val = -val;
        }

        // Integer part
        uint64_t int_part = static_cast<uint64_t>(val);
        buf = uint64_to_str(buf, int_part);

        // Decimal part (2 digits)
        *buf++ = '.';
        double frac = (val - int_part) * 100.0;
        uint32_t frac_int = static_cast<uint32_t>(frac + 0.5); // Round
        if (frac_int < 10)
            *buf++ = '0';
        buf = uint32_to_str(buf, frac_int);

        return buf;
    }

} // namespace fast_parse

// Optimized market data message structure
// Total size: 64 bytes (cache line aligned for optimal performance)
struct alignas(CACHELINE_SIZE) Message
{
    // Instrument symbol (8 bytes, fixed width)
    // Stored as uint64_t for faster copying
    union
    {
        char instrument[8];
        uint64_t instrument_u64;
    };

    // Prices (16 bytes, 8-byte aligned)
    double bid;
    double ask;

    // Timestamp and sequence (16 bytes)
    uint64_t timestamp_ns; // High-resolution timestamp
    uint32_t sequence;     // Monotonic sequence number
    uint16_t venue_id;     // Exchange identifier
    uint8_t update_type;   // 0=New, 1=Update, 2=Cancel
    uint8_t _reserved;     // Padding

    // Checksum for integrity (optional)
    uint32_t checksum;

    // Padding to fill cache line (20 bytes to reach 64)
    uint8_t _padding[20] = {0};

    // Constructor for fast initialization
    FORCE_INLINE HOT_CODE Message() noexcept : instrument_u64(0), bid(0), ask(0),
                                               timestamp_ns(0), sequence(0), venue_id(0), update_type(0), _reserved(0), checksum(0) {}

    // Initialize with values
    FORCE_INLINE HOT_CODE Message(const char *sym, double b, double a,
                                  uint64_t ts, uint32_t seq) noexcept
        : bid(b), ask(a), timestamp_ns(ts), sequence(seq), venue_id(1),
          update_type(0), _reserved(0), checksum(0)
    {
        set_instrument(sym);
        update_checksum();
    }

    // Set instrument symbol (fast, using uint64_t copy)
    FORCE_INLINE HOT_CODE void set_instrument(const char *sym) noexcept
    {
        // Copy 8 bytes at once (symbol must be <= 8 chars)
        instrument_u64 = *reinterpret_cast<const uint64_t *>(sym);
    }

    // Get instrument symbol
    FORCE_INLINE HOT_CODE const char *get_instrument() const noexcept
    {
        return instrument;
    }

    // Calculate checksum (fast XOR-based, only on meaningful data)
    // Uses memcpy to avoid strict aliasing violations
    FORCE_INLINE HOT_CODE void update_checksum() noexcept
    {
        uint32_t bid_lo, bid_hi, ask_lo, ask_hi;
        memcpy(&bid_lo, &bid, sizeof(uint32_t));
        memcpy(&bid_hi, reinterpret_cast<const char *>(&bid) + sizeof(uint32_t), sizeof(uint32_t));
        memcpy(&ask_lo, &ask, sizeof(uint32_t));
        memcpy(&ask_hi, reinterpret_cast<const char *>(&ask) + sizeof(uint32_t), sizeof(uint32_t));

        checksum = static_cast<uint32_t>(instrument_u64 ^ (instrument_u64 >> 32));
        checksum ^= bid_lo ^ bid_hi;
        checksum ^= ask_lo ^ ask_hi;
        checksum ^= static_cast<uint32_t>(timestamp_ns ^ (timestamp_ns >> 32));
        checksum ^= sequence;
        checksum ^= (static_cast<uint32_t>(venue_id) << 16) | (static_cast<uint32_t>(update_type) << 8);
    }

    // Verify checksum
    FORCE_INLINE HOT_CODE bool verify_checksum() const noexcept
    {
        uint32_t bid_lo, bid_hi, ask_lo, ask_hi;
        memcpy(&bid_lo, &bid, sizeof(uint32_t));
        memcpy(&bid_hi, reinterpret_cast<const char *>(&bid) + sizeof(uint32_t), sizeof(uint32_t));
        memcpy(&ask_lo, &ask, sizeof(uint32_t));
        memcpy(&ask_hi, reinterpret_cast<const char *>(&ask) + sizeof(uint32_t), sizeof(uint32_t));

        uint32_t computed = static_cast<uint32_t>(instrument_u64 ^ (instrument_u64 >> 32));
        computed ^= bid_lo ^ bid_hi;
        computed ^= ask_lo ^ ask_hi;
        computed ^= static_cast<uint32_t>(timestamp_ns ^ (timestamp_ns >> 32));
        computed ^= sequence;
        computed ^= (static_cast<uint32_t>(venue_id) << 16) | (static_cast<uint32_t>(update_type) << 8);
        return computed == checksum;
    }

    // Serialize to JSON (fast, zero-allocation, no library calls)
    FORCE_INLINE HOT_CODE size_t to_json(char *buffer, size_t buf_size) const noexcept
    {
        (void)buf_size; // Assume buffer is large enough (at least 128 bytes)

        char *p = buffer;

        // {"inst":"
        memcpy(p, R"({"inst":")", 9);
        p += 9;

        // Copy instrument (8 chars max, strip trailing nulls)
        size_t inst_len = 8;
        while (inst_len > 0 && instrument[inst_len - 1] == '\0')
            --inst_len;
        memcpy(p, instrument, inst_len);
        p += inst_len;

        // ","bid":
        memcpy(p, R"(","bid":)", 8);
        p += 8;

        // bid value
        p = fast_parse::double_to_str(p, bid);

        // ,"ask":
        memcpy(p, R"(,"ask":)", 7);
        p += 7;

        // ask value
        p = fast_parse::double_to_str(p, ask);

        // ,"ts":
        memcpy(p, R"(,"ts":)", 6);
        p += 6;

        // timestamp value
        p = fast_parse::uint64_to_str(p, timestamp_ns);

        // ,"seq":
        memcpy(p, R"(,"seq":)", 7);
        p += 7;

        // sequence value
        p = fast_parse::uint32_to_str(p, sequence);

        // }
        *p++ = '}';
        *p = '\0';

        return static_cast<size_t>(p - buffer);
    }

    // Parse from JSON (fast, minimal parsing using custom parsers)
    FORCE_INLINE HOT_CODE bool from_json(const char *json) noexcept
    {
        // Very simple parser for our fixed format
        // Format: {"inst":"SYMBOL","bid":price,"ask":price,"ts":timestamp,"seq":sequence}

        const char *inst_start = fast_parse::fast_find(json, "\"inst\":\"", 8);
        if (!inst_start)
            return false;
        inst_start += 8; // Skip "\"inst\":\""

        const char *inst_end = strchr(inst_start, '"');
        if (!inst_end || (inst_end - inst_start) > 8)
            return false;

        memcpy(instrument, inst_start, inst_end - inst_start);
        if (inst_end - inst_start < 8)
        {
            memset(instrument + (inst_end - inst_start), 0, 8 - (inst_end - inst_start));
        }

        // Parse bid using fast parser
        const char *bid_start = fast_parse::fast_find(json, "\"bid\":", 6);
        if (!bid_start)
            return false;
        bid = fast_parse::parse_double(bid_start + 6);

        // Parse ask using fast parser
        const char *ask_start = fast_parse::fast_find(json, "\"ask\":", 6);
        if (!ask_start)
            return false;
        ask = fast_parse::parse_double(ask_start + 6);

        // Parse timestamp using fast parser
        const char *ts_start = fast_parse::fast_find(json, "\"ts\":", 5);
        if (!ts_start)
            return false;
        timestamp_ns = fast_parse::parse_uint64(ts_start + 5);

        // Parse sequence using fast parser
        const char *seq_start = fast_parse::fast_find(json, "\"seq\":", 6);
        if (!seq_start)
            return false;
        sequence = fast_parse::parse_uint32(seq_start + 6);

        update_checksum();
        return true;
    }

    // Compare two messages (for equality)
    FORCE_INLINE HOT_CODE bool operator==(const Message &other) const noexcept
    {
        return instrument_u64 == other.instrument_u64 &&
               bid == other.bid &&
               ask == other.ask &&
               timestamp_ns == other.timestamp_ns &&
               sequence == other.sequence;
    }

    // Validate message (sanity checks)
    FORCE_INLINE HOT_CODE bool is_valid() const noexcept
    {
        return bid > 0.0 &&
               ask > bid && // Ask should be higher than bid
               timestamp_ns > 0 &&
               verify_checksum();
    }

    // Get spread
    FORCE_INLINE HOT_CODE double spread() const noexcept
    {
        return ask - bid;
    }

    // Get mid price
    FORCE_INLINE HOT_CODE double mid() const noexcept
    {
        return (bid + ask) / 2.0;
    }
};

// Static assertions to ensure optimal layout
STATIC_ASSERT(sizeof(Message) == 64, "Message must be 64 bytes (cache line)");
STATIC_ASSERT(offsetof(Message, bid) == 8, "bid at offset 8");
STATIC_ASSERT(offsetof(Message, ask) == 16, "ask at offset 16");
STATIC_ASSERT(offsetof(Message, timestamp_ns) == 24, "timestamp_ns at offset 24");

// Batch message structure for vectorized processing
struct MessageBatch
{
    static constexpr size_t BATCH_SIZE = 16; // 16 messages * 64 bytes = 1024 bytes

    Message messages[BATCH_SIZE];
    uint64_t batch_timestamp_ns;
    uint32_t batch_sequence;
    uint16_t count;
    uint16_t _padding; // Align to 8 bytes

    FORCE_INLINE HOT_CODE MessageBatch() noexcept
        : batch_timestamp_ns(0), batch_sequence(0), count(0), _padding(0) {}

    FORCE_INLINE HOT_CODE void clear() noexcept
    {
        count = 0;
        batch_timestamp_ns = 0;
    }

    FORCE_INLINE HOT_CODE bool add(const Message &msg) noexcept
    {
        if (count >= BATCH_SIZE)
            return false;
        messages[count++] = msg;
        return true;
    }

    FORCE_INLINE HOT_CODE size_t size_bytes() const noexcept
    {
        return count * sizeof(Message);
    }
};

// MessageBatch size: 16*64 + 8 + 4 + 2 + 2 + alignment padding = 1088 bytes
STATIC_ASSERT(sizeof(MessageBatch) == 1088, "MessageBatch must be 1088 bytes");