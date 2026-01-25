#include "order_book.h"

#include <algorithm>

void OrderBook::add_order(const Order& order) {
  Order new_order = order;
  new_order.timestamp_ns = ++timestamp_counter;

  orders_by_id[new_order.order_id] = new_order;
  Order* ptr = &orders_by_id[new_order.order_id];

  if (new_order.is_buy)
    bids.insert(ptr);
  else
    asks.insert(ptr);

  match_orders();
}

bool OrderBook::cancel_order(uint64_t order_id) {
  auto it = orders_by_id.find(order_id);
  if (it == orders_by_id.end()) return false;

  Order* ptr = &it->second;
  if (ptr->is_buy)
    bids.erase(ptr);
  else
    asks.erase(ptr);

  orders_by_id.erase(it);
  return true;
}

bool OrderBook::amend_order(uint64_t order_id, double new_price,
                            uint64_t new_quantity) {
  auto it = orders_by_id.find(order_id);
  if (it == orders_by_id.end()) return false;

  Order* ptr = &it->second;
  bool price_changed = (ptr->price != new_price);

  if (price_changed) {
    if (ptr->is_buy)
      bids.erase(ptr);
    else
      asks.erase(ptr);
    ptr->price = new_price;
  }

  ptr->quantity = new_quantity;

  if (price_changed) {
    if (ptr->is_buy)
      bids.insert(ptr);
    else
      asks.insert(ptr);
  }

  match_orders();
  return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& out_bids,
                             std::vector<PriceLevel>& out_asks) const {
  out_bids.clear();
  out_asks.clear();

  // Aggregate top N bids
  std::unordered_map<double, uint64_t> bid_agg;
  size_t count = 0;
  for (auto it : bids) {
    bid_agg[it->price] += it->quantity;
    if (++count >= depth * 5) break;  // safety
  }
  for (auto& [price, qty] : bid_agg) out_bids.push_back({price, qty});
  std::sort(out_bids.begin(), out_bids.end(),
            [](const PriceLevel& a, const PriceLevel& b) {
              return a.price > b.price;
            });

  // Aggregate top N asks
  std::unordered_map<double, uint64_t> ask_agg;
  count = 0;
  for (auto it : asks) {
    ask_agg[it->price] += it->quantity;
    if (++count >= depth * 5) break;
  }
  for (auto& [price, qty] : ask_agg) out_asks.push_back({price, qty});
  std::sort(out_asks.begin(), out_asks.end(),
            [](const PriceLevel& a, const PriceLevel& b) {
              return a.price < b.price;
            });

  if (out_bids.size() > depth) out_bids.resize(depth);
  if (out_asks.size() > depth) out_asks.resize(depth);
}

void OrderBook::print_book(size_t depth) const {
  std::vector<PriceLevel> top_bids, top_asks;
  get_snapshot(depth, top_bids, top_asks);

  std::cout << "\n========== ORDER BOOK ==========\n";
  std::cout << "-------- ASK (Sell) --------\n";
  for (const auto& lvl : top_asks) {
    std::cout << std::fixed << std::setprecision(2) << lvl.price
              << " | Qty: " << lvl.total_quantity << "\n";
  }
  std::cout << "-------- BID (Buy) --------\n";
  for (const auto& lvl : top_bids) {
    std::cout << std::fixed << std::setprecision(2) << lvl.price
              << " | Qty: " << lvl.total_quantity << "\n";
  }
  std::cout << "==============================\n";
}

// ----------------- Matching -----------------
void OrderBook::match_orders() {
  while (!bids.empty() && !asks.empty()) {
    Order* best_bid = *bids.begin();
    Order* best_ask = *asks.begin();

    if (best_bid->price < best_ask->price) break;

    uint64_t trade_qty = std::min(best_bid->quantity, best_ask->quantity);
    double trade_price = best_ask->price;  // trades at ask

    std::cout << "TRADE: " << trade_qty << " @ " << trade_price
              << " between BUY#" << best_bid->order_id << " and SELL#"
              << best_ask->order_id << "\n";

    best_bid->quantity -= trade_qty;
    best_ask->quantity -= trade_qty;

    if (best_bid->quantity == 0) {
      bids.erase(best_bid);
      orders_by_id.erase(best_bid->order_id);
    }
    if (best_ask->quantity == 0) {
      asks.erase(best_ask);
      orders_by_id.erase(best_ask->order_id);
    }
  }
}

// test cases
#include <iostream>

#include "order_book.h"
int main() {
  OrderBook ob;

  std::cout << "\n=== Test 1: Add Orders Without Matching ===\n";
  ob.add_order({1, true, 100.50, 10, 0});   // Buy 10 @ 100.50
  ob.add_order({2, true, 100.75, 20, 0});   // Buy 20 @ 100.75
  ob.add_order({3, false, 101.50, 15, 0});  // Sell 15 @ 101.50
  ob.add_order({4, false, 102.00, 25, 0});  // Sell 25 @ 102.00

  std::cout << "\n=== Test 2: Add Order That Triggers Matching ===\n";
  ob.add_order({5, true, 101.60, 30,
                0});  // Buy 30 @ 101.60 → Should match with SELL@101.50

  std::cout
      << "\n=== Test 3: Amend Order (increase price, triggers match) ===\n";
  ob.amend_order(1, 101.50, 10);  // Buy 10 → price increased → triggers match

  std::cout
      << "\n=== Test 4: Amend Order (only quantity change, no match) ===\n";
  ob.amend_order(2, 100.75, 5);  // Reduce quantity

  std::cout << "\n=== Test 5: Cancel Order ===\n";
  ob.cancel_order(4);  // Cancel Sell@102.00

  std::cout << "\n=== Test 6: Snapshot Top 2 Levels ===\n";
  std::vector<PriceLevel> bids, asks;
  ob.get_snapshot(2, bids, asks);

  std::cout << "Top Bids:\n";
  for (auto& lvl : bids)
    std::cout << "Price: " << lvl.price << ", Qty: " << lvl.total_quantity
              << "\n";

  std::cout << "Top Asks:\n";
  for (auto& lvl : asks)
    std::cout << "Price: " << lvl.price << ", Qty: " << lvl.total_quantity
              << "\n";

  return 0;
}
