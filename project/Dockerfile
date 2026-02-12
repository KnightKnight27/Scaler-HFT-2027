FROM gcc:11 AS builder
WORKDIR /app

COPY . .

RUN g++ -std=c++17 -I. -O2 -o order_book_app src/demo.cpp src/order_book.cpp

FROM ubuntu:22.04
WORKDIR /app

COPY --from=builder /app/order_book_app .

CMD ["./order_book_app"]
