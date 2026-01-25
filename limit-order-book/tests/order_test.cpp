#include <gtest/gtest.h>
#include "order.h"

TEST(OrderTest, CreateOrder) {
    Order order;
    order.order_id = 1;
    order.is_buy = true;
    order.price = 100.50;
    order.quantity = 10;
    order.timestamp_ns = 1234567890;

    EXPECT_EQ(order.order_id, 1);
    EXPECT_TRUE(order.is_buy);
    EXPECT_EQ(order.price, 100.50);
    EXPECT_EQ(order.quantity, 10);
    EXPECT_EQ(order.timestamp_ns, 1234567890);
}

TEST(OrderTest, ModifyOrder) {
    Order order;
    order.order_id = 2;
    order.is_buy = false;
    order.price = 200.75;
    order.quantity = 5;
    order.timestamp_ns = 1234567890;

    // Modify the order
    order.price = 210.00;
    order.quantity = 7;

    EXPECT_EQ(order.price, 210.00);
    EXPECT_EQ(order.quantity, 7);
}

TEST(OrderTest, OrderEquality) {
    Order order1;
    order1.order_id = 3;
    order1.is_buy = true;
    order1.price = 150.00;
    order1.quantity = 15;
    order1.timestamp_ns = 1234567890;

    Order order2;
    order2.order_id = 3;
    order2.is_buy = true;
    order2.price = 150.00;
    order2.quantity = 15;
    order2.timestamp_ns = 1234567890;

    EXPECT_EQ(order1.order_id, order2.order_id);
    EXPECT_EQ(order1.is_buy, order2.is_buy);
    EXPECT_EQ(order1.price, order2.price);
    EXPECT_EQ(order1.quantity, order2.quantity);
    EXPECT_EQ(order1.timestamp_ns, order2.timestamp_ns);
}