struct PriceLevel {
    double price;
    int total_quantity;

    PriceLevel(double p = 0.0, int qty = 0) : price(p), total_quantity(qty) {}
};