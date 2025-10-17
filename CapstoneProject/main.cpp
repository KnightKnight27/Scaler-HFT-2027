#include "order_book.cpp"

int main() {
  OrderBook book;

  book.add_order({1, true, 101, 2, 10});
  book.add_order({2, true, 102, 4, 20});
  book.add_order({3, true, 103, 6, 30});
  book.add_order({4, true, 104, 8, 40});
  book.add_order({5, true, 105, 10, 50});
  book.add_order({6, true, 106, 12, 60});
  book.add_order({7, true, 107, 14, 70});
  book.add_order({8, true, 108, 16, 80});
  book.add_order({9, true, 109, 18, 90});
  book.add_order({10, true, 110, 20, 100});
  book.add_order({11, true, 101, 22, 110});
  book.add_order({12, true, 102, 24, 120});
  book.add_order({13, true, 103, 26, 130});
  book.add_order({14, true, 104, 28, 140});
  book.add_order({15, true, 105, 30, 150});
  book.add_order({16, true, 106, 32, 160});
  book.add_order({17, true, 107, 34, 170});
  book.add_order({18, true, 108, 36, 180});
  book.add_order({19, true, 109, 38, 190});
  book.add_order({20, true, 110, 40, 200});
  book.add_order({21, true, 101, 42, 210});
  book.add_order({22, true, 102, 44, 220});
  book.add_order({23, true, 103, 46, 230});
  book.add_order({24, true, 104, 48, 240});
  book.add_order({25, true, 105, 50, 250});

  book.add_order({26, false, 111, 3, 260});
  book.add_order({27, false, 112, 6, 270});
  book.add_order({28, false, 113, 9, 280});
  book.add_order({29, false, 114, 12, 290});
  book.add_order({30, false, 115, 15, 300});
  book.add_order({31, false, 116, 18, 310});
  book.add_order({32, false, 117, 21, 320});
  book.add_order({33, false, 118, 24, 330});
  book.add_order({34, false, 119, 27, 340});
  book.add_order({35, false, 120, 30, 350});
  book.add_order({36, false, 111, 33, 360});
  book.add_order({37, false, 112, 36, 370});
  book.add_order({38, false, 113, 39, 380});
  book.add_order({39, false, 114, 42, 390});
  book.add_order({40, false, 115, 45, 400});
  book.add_order({41, false, 116, 48, 410});
  book.add_order({42, false, 117, 51, 420});
  book.add_order({43, false, 118, 54, 430});
  book.add_order({44, false, 119, 57, 440});
  book.add_order({45, false, 120, 60, 450});
  book.add_order({46, false, 111, 63, 460});
  book.add_order({47, false, 112, 66, 470});
  book.add_order({48, false, 113, 69, 480});
  book.add_order({49, false, 114, 72, 490});
  book.add_order({50, false, 115, 75, 500});

  book.print_book(10);
  return 0;
}