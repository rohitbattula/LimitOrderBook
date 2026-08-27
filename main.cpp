#include "order_book.h"

#include <iostream>

int main()
{
    OrderBook book;

    book.reserve(1024);

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10100,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    std::cout << "Initial book\n";

    if (auto bid = book.bestBid()) {
        std::cout << "Best bid: " << *bid << '\n';
    }

    if (auto ask = book.bestAsk()) {
        std::cout << "Best ask: " << *ask << '\n';
    }

    std::cout << '\n';

    // This buy limit order crosses the current best ask.
    book.submitOrder({
        .id = 3,
        .price = 10100,
        .side = Side::Buy,
        .quantity = 60,
        .type = OrderType::Limit
    });

    std::cout << "After crossing buy order\n";

    if (auto ask = book.bestAsk()) {
        std::cout << "Best ask: " << *ask << '\n';
    }
    else {
        std::cout << "No asks remaining\n";
    }

    const auto remainingSell = book.getOrder(2);

    if (remainingSell) {
        std::cout
            << "Remaining quantity on sell order #2: "
            << remainingSell->quantity
            << '\n';
    }

    std::cout << '\n';

    std::cout << "Trades generated:\n";

    for (const auto& trade : book.trades()) {
        std::cout
            << "Resting=" << trade.restingOrderId
            << " Aggressor=" << trade.aggressingOrderId
            << " Price=" << trade.price
            << " Quantity=" << trade.quantity
            << '\n';
    }

    return 0;
}