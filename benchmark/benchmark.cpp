#include "order_book.h"

#include <chrono>
#include <cstdint>
#include <iostream>

int main()
{
    constexpr std::uint64_t NUM_ORDERS = 1'000'000;

    OrderBook book;

    const auto start = std::chrono::steady_clock::now();

    for (std::uint64_t i = 1; i <= NUM_ORDERS; ++i) {

        const Side side =
            (i % 2 == 0)
                ? Side::Buy
                : Side::Sell;

        const Price price =
            (side == Side::Buy)
                ? 10000 - static_cast<Price>(i % 50)
                : 10100 + static_cast<Price>(i % 50);

        book.submitOrder({
            .id = i,
            .price = price,
            .side = side,
            .quantity = 100,
            .type = OrderType::Limit
        });
    }

    const auto end = std::chrono::steady_clock::now();

    const auto elapsed =
        std::chrono::duration<double>(end - start).count();

    const double ordersPerSecond =
        static_cast<double>(NUM_ORDERS) / elapsed;

    std::cout << "Orders: "
              << NUM_ORDERS
              << '\n';

    std::cout << "Elapsed: "
              << elapsed
              << " seconds\n";

    std::cout << "Throughput: "
              << ordersPerSecond / 1'000'000.0
              << " million orders/sec\n";
}