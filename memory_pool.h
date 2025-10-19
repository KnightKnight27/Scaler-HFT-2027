#pragma once
#include <cstdint>
#include <vector>
#include <stack>
#include <memory>
#include "order.h"

class MemoryPool {
private:
    static constexpr size_t BLOCK_SIZE = 4096;
    static constexpr size_t NODES_PER_BLOCK = BLOCK_SIZE / sizeof(OrderNode);

    struct Block {
        alignas(OrderNode) char data[BLOCK_SIZE];
        std::unique_ptr<Block> next;
    };

    std::unique_ptr<Block> head;
    std::stack<OrderNode*> free_nodes;
    size_t allocated_blocks;
    size_t total_allocated;
    size_t total_freed;

    void allocate_block();

public:
    MemoryPool();
    ~MemoryPool();

    OrderNode* allocate(const Order& order);
    OrderNode* allocate(Order&& order);
    void deallocate(OrderNode* node);

    size_t get_allocated_blocks() const { return allocated_blocks; }
    size_t get_total_allocated() const { return total_allocated; }
    size_t get_total_freed() const { return total_freed; }
    size_t get_active_nodes() const { return total_allocated - total_freed; }
};