#include <gtest/gtest.h>
#include "orderbook.h"

class OrderBookTest : public ::testing::Test {
protected:
    OrderBook orderBook;

    void SetUp() override {
        // Initialize the OrderBook before each test
    }

    void TearDown() override {
        // Clean up after each test if necessary
    }
};

TEST_F(OrderBookTest, AddOrder) {
    Order order1{1, true, 100.0, 10, 1234567890};
    orderBook.addOrder(order1);
    auto snapshot = orderBook.getSnapshot();
    EXPECT_EQ(snapshot.size(), 1);
    EXPECT_EQ(snapshot[0].order_id, order1.order_id);
}

TEST_F(OrderBookTest, CancelOrder) {
    Order order1{1, true, 100.0, 10, 1234567890};
    orderBook.addOrder(order1);
    orderBook.cancelOrder(order1.order_id);
    auto snapshot = orderBook.getSnapshot();
    EXPECT_EQ(snapshot.size(), 0);
}

TEST_F(OrderBookTest, AmendOrder) {
    Order order1{1, true, 100.0, 10, 1234567890};
    orderBook.addOrder(order1);
    Order amendedOrder{1, true, 105.0, 15, 1234567891};
    orderBook.amendOrder(amendedOrder);
    auto snapshot = orderBook.getSnapshot();
    EXPECT_EQ(snapshot.size(), 1);
    EXPECT_EQ(snapshot[0].price, amendedOrder.price);
    EXPECT_EQ(snapshot[0].quantity, amendedOrder.quantity);
}

TEST_F(OrderBookTest, GetSnapshot) {
    Order order1{1, true, 100.0, 10, 1234567890};
    Order order2{2, false, 95.0, 5, 1234567891};
    orderBook.addOrder(order1);
    orderBook.addOrder(order2);
    auto snapshot = orderBook.getSnapshot();
    EXPECT_EQ(snapshot.size(), 2);
}