#pragma once
#include <iostream>
#include <cstdint>
#include <vector>
#include <string>
#include <map>
#include "helper.cpp"

// I created "helper.cpp" for beautiful formatting
// of doubles and integers in fixed width fields.
// It is not very stable, majorly will bug out on
// negative numbers or very large numbers, but it
// works fine for the limited scope of this project.

// I also used some unicodes for beautiful table
// borders. If your terminal does not support it,
// you may see some weird characters in the output.

char better_table_line_1[] = "┌────┬────┐";
char better_table_line_2[] = "│    │    │";
char better_table_line_3[] = "├────┼────┤";
char better_table_line_4[] = "│    │    │";
char better_table_line_5[] = "└────┴────┘";

using namespace std;

struct PriceLevel {
  double price;
  uint64_t total_quantity;
};

struct Order {
  uint64_t order_id;
  bool is_buy;
  double price;
  uint64_t quantity;
  uint64_t timestamp_ns;
};

class OrderBook {
private:
  map<uint64_t, const Order*> order_map;
  
  vector<const Order*> buy_orders;
  vector<const Order*> sell_orders;
public:
  // AT
  ~OrderBook() {
    for (auto& entry : order_map)
      delete entry.second;
    
    order_map.clear();
    buy_orders.clear();
    sell_orders.clear();
  }

  // TA
  void add_order(const Order& order) {
    const Order* savedOrder = new Order(order);

    order_map[savedOrder->order_id] = savedOrder;
    vector<const Order*>* orders = (savedOrder->is_buy)
      ? &buy_orders
      : &sell_orders;

    orders->push_back(savedOrder);
    sort(orders->begin(), orders->end(), [](
      const Order* a,
      const Order* b
    ) {
      if (a->price == b->price)
        return a->timestamp_ns < b->timestamp_ns;

      return a->is_buy
        ? a->price > b->price
        : a->price < b->price;
    });
  }

  // DI
  bool cancel_order(uint64_t order_id) {
    const Order* order = order_map[order_id];
    if (!order) return false;

    int index = -1;
    vector<const Order*>* orders = (order->is_buy)
      ? &buy_orders
      : &sell_orders;
    
    for (size_t i = 0; (i < orders->size()) && index == -1; ++i)
      if (orders->at(i)->order_id == order_id)
        index = i;

    orders->erase(orders->begin() + index);
    order_map.erase(order_id);

    return true;
  }

  // TY
  bool amend_order(
    uint64_t order_id,
    double new_price,
    uint64_t new_quantity
  ) {
    const Order* order = order_map[order_id];
    if (!order) return false;

    const Order amended_order = {
      order->order_id,
      order->is_buy,
      new_price,
      new_quantity,
      order->timestamp_ns
    };

    cancel_order(order_id);
    add_order(amended_order);

    return true;
  }

  // A
  void get_snapshot(
    size_t depth,
    vector<PriceLevel>& bids,
    vector<PriceLevel>& asks
  ) const {
    vector<pair<vector<const Order*>*, vector<PriceLevel>*>> sides = {
      { (vector<const Order*>*)&buy_orders, &bids },
      { (vector<const Order*>*)&sell_orders, &asks }
    };

    for (pair<vector<const Order*>*, vector<PriceLevel>*> side: sides) {
      vector<const Order*> orders = *side.first;
      vector<PriceLevel>* aggregated = side.second;

      aggregated->clear();
      if (orders.size() == 0)
        continue;

      aggregated->push_back({
        orders[0]->price,
        orders[0]->quantity
      });

      for (const Order* order: orders) {
        if (aggregated->back().price == order->price) {
          aggregated->back().total_quantity += order->quantity;
          continue;
        }

        if (aggregated->size() == depth)
          break;

        aggregated->push_back({
          order->price,
          order->quantity
        });
      }
    }
  }

  void print_book(size_t depth = 10) const {
    vector<PriceLevel> bids;
    vector<PriceLevel> asks;
    
    get_snapshot(depth, bids, asks);

    cout << "┌────────────────────";
    cout << "───────────────────┐" << endl;

    cout << "│              ";
    cout << "ORDER BOOK";
    cout << "               │";
    cout << endl;

    cout << "├───────────────────┬";
    cout << "───────────────────┤" << endl;

    cout << "│        BID        │ ";
    cout << "       ASK        │" << endl;

    cout << "├───────────────────┼";
    cout << "───────────────────┤" << endl;

    for (size_t i = 0; i < depth; ++i) {
      double bid_price = bids[i].price;
      uint64_t bid_qty = bids[i].total_quantity;
      
      double ask_price = asks[i].price;
      uint64_t ask_qty = asks[i].total_quantity;

      cout << "│ ";
      cout << str_dbl_2f_al(bid_price, 10) << "-";
      cout << str_int_2f_ar(bid_qty, 6) << " │ ";
      cout << str_dbl_2f_al(ask_price, 10) << "-";
      cout << str_int_2f_ar(ask_qty, 6) << " │";
      cout << endl;
    }

    cout << "└───────────────────┴";
    cout << "───────────────────┘" << endl;
  }
};

