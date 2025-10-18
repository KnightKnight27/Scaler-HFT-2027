#include "order_book.cpp"

int main() {
  OrderBook book;

  // Buy orders (bids) - prices decreasing from best bid
  book.add_order({1, true, 99.95, 500, 1000000000});
  book.add_order({2, true, 99.90, 750, 1000500000});
  book.add_order({3, true, 99.85, 1000, 1001000000});
  book.add_order({4, true, 99.80, 250, 1001500000});
  book.add_order({5, true, 99.75, 500, 1002000000});
  book.add_order({6, true, 99.70, 1500, 1002500000});
  book.add_order({7, true, 99.65, 300, 1003000000});
  book.add_order({8, true, 99.60, 800, 1003500000});
  book.add_order({9, true, 99.55, 600, 1004000000});
  book.add_order({10, true, 99.50, 2000, 1004500000});
  book.add_order({11, true, 99.45, 400, 1005000000});
  book.add_order({12, true, 99.40, 900, 1005500000});
  book.add_order({13, true, 99.35, 700, 1006000000});
  book.add_order({14, true, 99.30, 1200, 1006500000});
  book.add_order({15, true, 99.25, 350, 1007000000});
  book.add_order({16, true, 99.20, 550, 1007500000});
  book.add_order({17, true, 99.15, 850, 1008000000});
  book.add_order({18, true, 99.10, 450, 1008500000});
  book.add_order({19, true, 99.05, 1100, 1009000000});
  book.add_order({20, true, 99.00, 2500, 1009500000});
  book.add_order({21, true, 98.95, 650, 1010000000});
  book.add_order({22, true, 98.90, 950, 1010500000});
  book.add_order({23, true, 98.85, 750, 1011000000});
  book.add_order({24, true, 98.80, 1300, 1011500000});
  book.add_order({25, true, 98.75, 500, 1012000000});

  // Sell orders (asks) - prices increasing from best ask
  book.add_order({26, false, 100.05, 600, 1012500000});
  book.add_order({27, false, 100.10, 800, 1013000000});
  book.add_order({28, false, 100.15, 1100, 1013500000});
  book.add_order({29, false, 100.20, 300, 1014000000});
  book.add_order({30, false, 100.25, 550, 1014500000});
  book.add_order({31, false, 100.30, 1400, 1015000000});
  book.add_order({32, false, 100.35, 400, 1015500000});
  book.add_order({33, false, 100.40, 900, 1016000000});
  book.add_order({34, false, 100.45, 700, 1016500000});
  book.add_order({35, false, 100.50, 2200, 1017000000});
  book.add_order({36, false, 100.55, 450, 1017500000});
  book.add_order({37, false, 100.60, 850, 1018000000});
  book.add_order({38, false, 100.65, 650, 1018500000});
  book.add_order({39, false, 100.70, 1250, 1019000000});
  book.add_order({40, false, 100.75, 380, 1019500000});
  book.add_order({41, false, 100.80, 620, 1020000000});
  book.add_order({42, false, 100.85, 920, 1020500000});
  book.add_order({43, false, 100.90, 500, 1021000000});
  book.add_order({44, false, 100.95, 1180, 1021500000});
  book.add_order({45, false, 101.00, 2800, 1022000000});
  book.add_order({46, false, 101.05, 720, 1022500000});
  book.add_order({47, false, 101.10, 980, 1023000000});
  book.add_order({48, false, 101.15, 840, 1023500000});
  book.add_order({49, false, 101.20, 1420, 1024000000});
  book.add_order({50, false, 101.25, 560, 1024500000});
  
  book.print_book(15);
  return 0;
}