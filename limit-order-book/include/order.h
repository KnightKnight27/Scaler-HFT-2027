struct Order {
    int order_id;
    bool is_buy; // true for buy orders, false for sell orders
    double price;
    int quantity;
    long long timestamp_ns; // timestamp in nanoseconds for order creation

    Order(int id, bool buy, double p, int qty, long long timestamp)
        : order_id(id), is_buy(buy), price(p), quantity(qty), timestamp_ns(timestamp) {}
};