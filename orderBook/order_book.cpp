#include "order_book.h"
#include <chrono> 
#include <algorithm>

using namespace std;

void OrderBook::process_matching(Order& incoming_order) {
    if (incoming_order.quantity == 0) return;

    if (incoming_order.is_buy) {
        while (!asks_.empty()) {
            auto best_ask_it = asks_.begin();
            double best_ask_price = best_ask_it->first;

            if (incoming_order.price < best_ask_price) {
                break;
            }

            InternalPriceLevel& level = best_ask_it->second;
            for (auto order_it = level.orders.begin(); order_it != level.orders.end() && incoming_order.quantity > 0; ) {
                Order& resting_order = *order_it;
                uint64_t trade_quantity = std::min(incoming_order.quantity, resting_order.quantity);

                cout << "TRADE EXECUTED: Buy Order " << incoming_order.order_id 
                     << " matched Sell Order " << resting_order.order_id
                     << " Price: " << best_ask_price << " Qty: " << trade_quantity << endl;
                
                incoming_order.quantity -= trade_quantity;
                resting_order.quantity -= trade_quantity;
                level.total_quantity -= trade_quantity;

                if (resting_order.quantity == 0) {
                    order_lookup_.erase(resting_order.order_id);
                    order_it = level.orders.erase(order_it);
                } else {
                    ++order_it;
                }
            }

            if (level.orders.empty()) {
                asks_.erase(best_ask_it);
            }

            if (incoming_order.quantity == 0) {
                break;
            }
        }
    } else {
        while (!bids_.empty()) {
            auto best_bid_it = bids_.begin();
            double best_bid_price = best_bid_it->first;

            if (incoming_order.price > best_bid_price) {
                break;
            }

            InternalPriceLevel& level = best_bid_it->second;
            for (auto order_it = level.orders.begin(); order_it != level.orders.end() && incoming_order.quantity > 0; ) {
                Order& resting_order = *order_it;
                uint64_t trade_quantity = std::min(incoming_order.quantity, resting_order.quantity);

                cout << "TRADE EXECUTED: Sell Order " << incoming_order.order_id 
                     << " matched Buy Order " << resting_order.order_id
                     << " Price: " << best_bid_price << " Qty: " << trade_quantity << endl;

                incoming_order.quantity -= trade_quantity;
                resting_order.quantity -= trade_quantity;
                level.total_quantity -= trade_quantity;

                if (resting_order.quantity == 0) {
                    order_lookup_.erase(resting_order.order_id);
                    order_it = level.orders.erase(order_it);
                } else {
                    ++order_it;
                }
            }

            if (level.orders.empty()) {
                bids_.erase(best_bid_it);
            }

            if (incoming_order.quantity == 0) {
                break;
            }
        }
    }
}

bool OrderBook::execute_cancel(uint64_t order_id) {
    auto lookup_it = order_lookup_.find(order_id);
    if (lookup_it == order_lookup_.end()) {
        return false;
    }

    OrderLookupEntry& entry = lookup_it->second;
    const double price = entry.price;
    const OrderIterator& order_it = entry.list_it;
    const uint64_t quantity_to_remove = order_it->quantity;
    const bool is_buy = order_it->is_buy;

    if (is_buy) {
        auto level_it = bids_.find(price);
        if (level_it == bids_.end()) {
            order_lookup_.erase(lookup_it);
            return false;
        }

        InternalPriceLevel& level = level_it->second;

        if (level.total_quantity >= quantity_to_remove) {
            level.total_quantity -= quantity_to_remove;
        } else {
            level.total_quantity = 0;
        }

        level.orders.erase(order_it);

        if (level.orders.empty()) {
            bids_.erase(level_it);
        }

    } else {
        auto level_it = asks_.find(price);
        if (level_it == asks_.end()) {
            order_lookup_.erase(lookup_it);
            return false;
        }

        InternalPriceLevel& level = level_it->second;

        if (level.total_quantity >= quantity_to_remove) {
            level.total_quantity -= quantity_to_remove;
        } else {
            level.total_quantity = 0;
        }

        level.orders.erase(order_it);

        if (level.orders.empty()) {
            asks_.erase(level_it);
        }
    }
    
    order_lookup_.erase(lookup_it);

    return true;
}

void OrderBook::add_order(const Order& order_in) {
    if (order_in.quantity == 0) return;

    if (order_lookup_.count(order_in.order_id)) {
        cout << "Error: Order ID " << order_in.order_id << " already exists. Cannot add." << endl;
        return;
    }

    Order working_order = order_in;

    process_matching(working_order);

    if (working_order.quantity > 0) {
        InternalPriceLevel* level;
        
        if (working_order.is_buy) {
            level = &bids_[working_order.price];
        } else {
            level = &asks_[working_order.price];
        }

        level->total_quantity += working_order.quantity;

        level->orders.push_back(working_order);

        OrderLookupEntry entry;
        entry.price = working_order.price;
        entry.list_it = std::prev(level->orders.end());
        
        order_lookup_[working_order.order_id] = entry;
        
        cout << "Order " << working_order.order_id << " resting in book at " << working_order.price 
             << " Qty: " << working_order.quantity << " (Original Qty: " << order_in.quantity << ")" << endl;
    } else {
        cout << "Order " << order_in.order_id << " fully executed as a market/crossing order." << endl;
    }
}

bool OrderBook::cancel_order(uint64_t order_id) {
    return execute_cancel(order_id);
}

bool OrderBook::amend_order(uint64_t order_id, double new_price, uint64_t new_quantity) {
    auto lookup_it = order_lookup_.find(order_id);
    if (lookup_it == order_lookup_.end()) {
        cout << "Error: Order ID " << order_id << " not found for amendment." << endl;
        return false;
    }

    const OrderLookupEntry& entry = lookup_it->second;
    const double current_price = entry.price;
    OrderIterator current_order_it = entry.list_it;
    
    if (new_quantity == 0) {
        return cancel_order(order_id);
    }

    if (!price_equal(current_price, new_price)) {
        Order old_order = *current_order_it;
        
        if (!execute_cancel(order_id)) {
            return false;
        }
        
        Order new_order = old_order;
        new_order.price = new_price;
        new_order.quantity = new_quantity;
        new_order.timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        
        add_order(new_order);

    } else {
        InternalPriceLevel* level;
        if (current_order_it->is_buy) {
            level = &bids_[current_price];
        } else {
            level = &asks_[current_price];
        }

        uint64_t old_quantity = current_order_it->quantity;
        
        if (level->total_quantity >= old_quantity) {
            level->total_quantity -= old_quantity;
        } else {
            level->total_quantity = 0;
        }
        level->total_quantity += new_quantity;

        current_order_it->quantity = new_quantity;

        cout << "Amended Order " << order_id << " Quantity: " << old_quantity << " -> " << new_quantity << endl;
    }

    return true;
}

void OrderBook::get_snapshot(size_t depth, std::vector<PriceLevel>& bids, std::vector<PriceLevel>& asks) const {
    bids.clear();
    asks.clear();
    
    size_t count = 0;
    for (const auto& pair : bids_) {
        if (count >= depth) break;
        
        PriceLevel level;
        level.price = pair.first;
        level.total_quantity = pair.second.total_quantity;
        bids.push_back(level);
        count++;
    }

    count = 0;
    for (const auto& pair : asks_) {
        if (count >= depth) break;
        
        PriceLevel level;
        level.price = pair.first;
        level.total_quantity = pair.second.total_quantity;
        asks.push_back(level);
        count++;
    }
}

void OrderBook::print_book(size_t depth) const {
    vector<PriceLevel> bids, asks;
    get_snapshot(depth, bids, asks);

    cout << "\n--------------------------------------------------" << endl;
    cout << "             LIMIT ORDER BOOK SNAPSHOT            " << endl;
    cout << "--------------------------------------------------" << endl;
    
    printf("| %10s | %10s || %10s | %10s |\n", "BID QTY", "BID PRICE", "ASK PRICE", "ASK QTY");
    printf("|------------|------------||------------|------------|\n");
    
    for (int i = asks.size() - 1; i >= 0; --i) {
        printf("| %10s | %10s || %10.2f | %10lu |\n", "", "", asks[i].price, asks[i].total_quantity);
    }
    
    if (bids.empty() && asks.empty()) {
         printf("| %10s | %10s || %10s | %10s |\n", "", "EMPTY", "EMPTY", "");
    } else {
        printf("|------------|------------||------------|------------| <--- SPREAD\n");
    }

    for (size_t i = 0; i < bids.size(); ++i) {
        printf("| %10lu | %10.2f || %10s | %10s |\n", bids[i].total_quantity, bids[i].price, "", "");
    }
    
    cout << "--------------------------------------------------" << endl;
}