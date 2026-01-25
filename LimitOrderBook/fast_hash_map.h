#pragma once

#include <cstdint>
#include <cstring>
#include <utility>

// A cache-optimized hash map implementation for fast key-value storage and retrieval.
// Uses open addressing with linear probing and power-of-2 sizing for fast modulo
// Pre-allocated to avoid rehashing overhead.
template<typename Key, typename Value, size_t Capacity = 1048576>
class FastHashMap {
private:
    static constexpr size_t EMPTY_KEY = 0;  // 0 is reserved as empty marker
    static constexpr size_t CAPACITY = Capacity;
    static constexpr size_t MASK = CAPACITY - 1;  // For fast modulo with power-of-2
    
    static_assert((CAPACITY & (CAPACITY - 1)) == 0, "Capacity must be power of 2");
    
    struct Entry {
        Key key;
        Value value;
        
        Entry() : key(EMPTY_KEY), value(nullptr) {}
    };
    
    Entry* entries_;
    size_t size_;
    
    // Optimized: Minimal computation for speed
    inline size_t hash(Key key) const {
        key ^= key >> 32;
        return static_cast<size_t>(key & MASK);
    }
    
public:
    FastHashMap() : size_(0) {
        entries_ = new Entry[CAPACITY];
    }
    
    ~FastHashMap() {
        delete[] entries_;
    }
    
    // Non-copyable
    FastHashMap(const FastHashMap&) = delete;
    FastHashMap& operator=(const FastHashMap&) = delete;
    
    // Ultra-fast: Linear probing with minimal branches
    inline void insert(Key key, Value value) {
        size_t index = hash(key);
        
        while (entries_[index].key != EMPTY_KEY) [[unlikely]] {
            if (entries_[index].key == key) [[unlikely]] {
                entries_[index].value = value;
                return;
            }
            index = (index + 1) & MASK;
        }
        
        entries_[index].key = key;
        entries_[index].value = value;
        ++size_;
    }
    
    // Ultra-fast: Optimized lookup path
    inline Value find(Key key) const {
        size_t index = hash(key);
        Key target_key = entries_[index].key;
        
        // Fast path: direct hit
        if (target_key == key) [[likely]] {
            return entries_[index].value;
        }
        if (target_key == EMPTY_KEY) [[unlikely]] {
            return nullptr;
        }
        
        // Probe
        do {
            index = (index + 1) & MASK;
            target_key = entries_[index].key;
            if (target_key == key) [[likely]] {
                return entries_[index].value;
            }
        } while (target_key != EMPTY_KEY);
        
        return nullptr;
    }
    
    // Ultra-fast: Streamlined erase
    inline void erase(Key key) {
        size_t index = hash(key);
        
        while (entries_[index].key != EMPTY_KEY) [[likely]] {
            if (entries_[index].key == key) [[likely]] {
                // Backward shift
                size_t hole = index;
                size_t next = (index + 1) & MASK;
                
                while (entries_[next].key != EMPTY_KEY) [[likely]] {
                    size_t ideal = hash(entries_[next].key);
                    
                    bool should_move;
                    if (hole < next) {
                        should_move = (ideal <= hole) || (ideal > next);
                    } else {
                        should_move = (ideal <= hole) && (ideal > next);
                    }
                    
                    if (should_move) {
                        entries_[hole] = entries_[next];
                        hole = next;
                    }
                    
                    next = (next + 1) & MASK;
                }
                
                entries_[hole].key = EMPTY_KEY;
                entries_[hole].value = nullptr;
                --size_;
                return;
            }
            index = (index + 1) & MASK;
        }
    }
    
    // Check if key exists
    inline bool contains(Key key) const {
        return find(key) != nullptr;
    }
    
    // Get current size
    inline size_t size() const {
        return size_;
    }
    
    // Check if empty
    inline bool empty() const {
        return size_ == 0;
    }
    
    // Get load factor
    inline double load_factor() const {
        return static_cast<double>(size_) / CAPACITY;
    }
};
