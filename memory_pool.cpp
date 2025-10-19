#include "memory_pool.h"
#include <iostream>

MemoryPool::MemoryPool() : allocated_blocks(0), total_allocated(0), total_freed(0) {
    allocate_block();
}

MemoryPool::~MemoryPool() {
    while (!free_nodes.empty()) {
        free_nodes.pop();
    }
}

void MemoryPool::allocate_block() {
    auto new_block = std::make_unique<Block>();
    OrderNode* nodes = reinterpret_cast<OrderNode*>(new_block->data);

    for (size_t i = 0; i < NODES_PER_BLOCK; ++i) {
        free_nodes.push(&nodes[i]);
    }

    new_block->next = std::move(head);
    head = std::move(new_block);
    allocated_blocks++;
}

OrderNode* MemoryPool::allocate(const Order& order) {
    if (free_nodes.empty()) {
        allocate_block();
    }

    OrderNode* node = free_nodes.top();
    free_nodes.pop();

    new (node) OrderNode(order);
    total_allocated++;

    return node;
}

OrderNode* MemoryPool::allocate(Order&& order) {
    if (free_nodes.empty()) {
        allocate_block();
    }

    OrderNode* node = free_nodes.top();
    free_nodes.pop();

    new (node) OrderNode(std::move(order));
    total_allocated++;

    return node;
}

void MemoryPool::deallocate(OrderNode* node) {
    if (!node) return;

    node->~OrderNode();
    free_nodes.push(node);
    total_freed++;
}