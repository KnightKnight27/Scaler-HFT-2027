CXX := g++
CXXFLAGS := -std=c++17 -O3 -Wall -Wextra -pedantic -march=native

SRC := demo.cpp order_book.cpp
HDR := order_book.h
BIN := order_book_demo

.PHONY: all run clean

all: $(BIN)

$(BIN): $(SRC) $(HDR)
	$(CXX) $(CXXFLAGS) -o $(BIN) $(SRC)

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(BIN)


