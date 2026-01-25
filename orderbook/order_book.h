#pragma once
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <set>
#include <unordered_map>
#include <vector>

struct Order {
  uint64_t order_id;
  bool is_buy;
  double price;
  uint64_t quantity;
  uint64_t timestamp_ns;
};

struct PriceLevel {
  double price;
  uint64_t total_quantity;
};

// Comparator for buy orders (bids): higher price first, then earlier timestamp
struct BidComparator {
  bool operator()(const Order* lhs, const Order* rhs) const {
    if (lhs->price != rhs->price) return lhs->price > rhs->price;
    if (lhs->timestamp_ns != rhs->timestamp_ns)
      return lhs->timestamp_ns < rhs->timestamp_ns;
    return lhs->order_id < rhs->order_id;  // final tie-breaker
  }
};

// Comparator for sell orders (asks): lower price first, then earlier timestamp
struct AskComparator {
  bool operator()(const Order* lhs, const Order* rhs) const {
    if (lhs->price != rhs->price) return lhs->price < rhs->price;
    if (lhs->timestamp_ns != rhs->timestamp_ns)
      return lhs->timestamp_ns < rhs->timestamp_ns;
    return lhs->order_id < rhs->order_id;
  }
};

class OrderBook {
 private:
  std::unordered_map<uint64_t, Order> orders_by_id;
  std::set<Order*, BidComparator> bids;
  std::set<Order*, AskComparator> asks;
  uint64_t timestamp_counter = 0;

  void match_orders();

 public:
  void add_order(const Order& order);
  bool cancel_order(uint64_t order_id);
  bool amend_order(uint64_t order_id, double new_price, uint64_t new_quantity);
  void get_snapshot(size_t depth, std::vector<PriceLevel>& out_bids,
                    std::vector<PriceLevel>& out_asks) const;
  void print_book(size_t depth = 10) const;
};
