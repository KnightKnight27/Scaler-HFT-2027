#include "order_book.h"
#include <iostream>
#include <algorithm>

using namespace std;

#define endl '\n';


void OrderBook::match_orders(){

    while(!bids.empty() && !asks.empty()){
        Order* best_bids = *bids.begin();
        Order* best_asks = *asks.begin();

        if(best_bids->price < best_asks->price){
            break;
        }
    

        uint64_t quanty_to_trade = min(best_bids->quantity, best_asks->quantity);

        double trade_price = (best_asks->price)>>1;

        cout << "MATCHED TRADE: " << quanty_to_trade << " @ " << trade_price << " between BUY#" << best_bids->order_Id << " and SELL#" << best_asks->order_Id << endl;

        best_bids->quantity -= quanty_to_trade;
        best_asks->quantity -= quanty_to_trade;

        if(best_bids->quantity == 0){
            bids.erase(best_bids);
            orders_by_id.erase(best_bids->order_Id);
        }
        if(best_asks->quantity == 0){
            asks.erase(best_asks);
            orders_by_id.erase(best_asks->order_Id);
        }
    }
}

void OrderBook::add_order(const Order& order){
    Order new_order = order;
    new_order.timestamp_ns = ++count_timestamp_ns;

    orders_by_id[new_order.order_Id] = new_order;

    Order* ptr = &orders_by_id[new_order.order_Id];

    if(new_order.is_buy){
        bids.insert(ptr);
    }
    else{
        asks.insert(ptr);
    }

    match_orders();
}

bool OrderBook::cancel_order(uint64_t order_Id){

    auto it = orders_by_id.find(order_Id);

    if(it == orders_by_id.end()) return false;

    Order* ptr = &it->second;
    if(ptr->is_buy){
        bids.erase(ptr);
    }
    else{
        asks.erase(ptr);
    }
    orders_by_id.erase(it);
    return true;
}

bool OrderBook::modify_order(uint64_t order_Id, uint64_t new_quantity, double new_price){

    auto it = orders_by_id.find(order_Id);

    if(it == orders_by_id.end()) return false;

    Order* ptr = &it->second;
    bool price_changed = (ptr->price != new_price);

    if(price_changed){
        if(ptr->is_buy){
            bids.erase(ptr);
        }
        else{
            asks.erase(ptr);
        }
        ptr->price = new_price;
    }

    ptr->quantity = new_quantity;

    if(price_changed){
        if(ptr->is_buy){
            bids.insert(ptr);
        }
        else{
            asks.insert(ptr);
        }
    }
    match_orders();
    return true;

}

void OrderBook::get_snapshot(size_t max_levels, vector<PriceLevel> &out_bids, vector<PriceLevel> &out_asks) const{

    out_bids.clear();
    out_asks.clear();

    // collect and group the top N bids and asks

    //bids 
    unordered_map<double, uint64_t> bid_aggregatn;
    size_t count  =0;

    for(auto it: bids){
        bid_aggregatn[it->price] += it->quantity;
        count++;
        if(count >= max_levels * 4) break; 
    }

    for(auto it: bid_aggregatn){
        out_bids.push_back({it.second, it.first});
    }
    sort(out_bids.begin(), out_bids.end(), [](const PriceLevel& a, const PriceLevel& b){
        return a.price > b.price;
    });

    //asks
    unordered_map<double, uint64_t> ask_aggregation;
    count = 0;

    for(auto it: asks){
        ask_aggregation[it->price] += it->quantity;
        count++;
        if(count >= max_levels * 4 ) break;
    }

    for(auto it: ask_aggregation){
        out_asks.push_back({it.second, it.first});
    }
    sort(out_asks.begin(), out_asks.end(), [](const PriceLevel& a, const PriceLevel& b){
        return a.price < b.price;
    });

    if(out_bids.size() > max_levels){
        out_bids.resize(max_levels);
    }
    if(out_asks.size() > max_levels){
        out_asks.resize(max_levels);
    }
    
}

void OrderBook::print_order_book(size_t max_levels) const{

    vector<PriceLevel> top_bids, top_asks;
    get_snapshot(max_levels, top_bids, top_asks);

    cout << "Order Book:" << endl;
    
    cout << "--------------- ASK(SELL) -----------------" << endl;

    for(const auto& level: top_asks){
        cout << fixed << setprecision(2) << level.price << " : " << level.total_quantity << endl;
    }
    cout << "--------------- BID(BUY) -----------------" << endl;
    for(const auto& level: top_bids){
        cout << fixed << setprecision(2) << level.price << " : " << level.total_quantity << endl;
    }
    cout << "--------------------------------------------" << endl;
}


// now matching 
// see up 



// time to test the order book
int main(){
    OrderBook order_book;


    cout << "\n ===TEST 1: Add Orders Without Matching ===\n";
    order_book.add_order({1, true, 100, 0, 100.0}); //BUY 100 units @ 100.0
    order_book.add_order({2, false, 50, 0, 100.75}); //SELL 50 units @ 100.75

    order_book.add_order({3, true, 25, 0, 100.50}); //BUY 25 units @ 100.50
    order_book.add_order({4, false, 30, 0, 102.25}); //SELL 30 units @ 102.25

    order_book.add_order({5, true, 15, 0, 101.00}); //BUY 15 units @ 101.00
    order_book.add_order({6, false, 20, 0, 101.50}); //SELL 20 units @ 101.50

    order_book.add_order({7, true, 5, 0, 101.25}); //BUY 5 units @ 101.25
    order_book.add_order({8, false, 15, 0, 101.75}); //SELL 15 units @ 101.75

    order_book.add_order({9, true, 10, 0, 101.00}); //BUY 10 units @ 101.00
    order_book.add_order({10, false, 10, 0, 101.50}); //SELL 10 units @ 101.50


    cout << "\n ===TEST 2: Add Orders With Matching ===\n";

    order_book.add_order({11, true, 20, 0, 100.75}); //BUY 20 units @ 100.75 -> should match with SELL @ 100.25
    order_book.add_order({12, false, 15, 0, 100.25}); //SELL 15 units @ 100.25 -> should match with BUY @ 100.75
    order_book.add_order({13, true, 15, 0, 100.50}); //BUY 15 units @ 100.50 -> should match with SELL @ 100.25
    order_book.add_order({14, false, 20, 0, 100.25}); //SELL 20 units @ 100.25 -> should match with BUY @ 100.50


    cout << "\n === TEST 3: Modify Orders (price increase) ===\n";
    order_book.modify_order(11, 10, 100.75); //modify BUY @ 100.75 to 10 units @ 100.75
    order_book.modify_order(12, 10, 100.25); //modify SELL @ 100.25 to 10 units @ 100.25

    cout << "\n === TEST 4: Modify Orders (only quantity decrease, no matching) ===\n";
    order_book.modify_order(13, 5, 100.50); //modify BUY @ 100.50 to 5 units @ 100.50
    order_book.modify_order(14, 5, 100.25); //modify SELL @ 100.25 to 5 units @ 100.25

    cout << "\n " << " === TEST 5: Cancel Orders ===\n";
    order_book.cancel_order(11); //cancel BUY @ 100.75
    order_book.cancel_order(12); //cancel SELL @ 100.25

    cout << "\n " << " === TEST 6: Print Order Book ===\n";

    vector<PriceLevel> bids, asks;
    order_book.get_snapshot(10, bids, asks);
    cout << "\n TOp 10 Bids:" << endl;
    for(const auto& level: bids){
        cout << fixed << setprecision(2) << level.price << " : " << level.total_quantity << endl;
    }
    cout << "\n TOp 10 Asks:" << endl;
    for(const auto& level: asks){
        cout << fixed << setprecision(2) << level.price << " : " << level.total_quantity << endl;
    }

    cout << "\n " << " === TEST 7: Print Order Book with max levels 5 ===\n";
    order_book.print_order_book(5);



    return 0;
}
