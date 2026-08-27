//
// Created by rohit on 8/25/26.
//
#include "order_book.h"

#include <cstdint>
#include <vector>

int main()
{
    constexpr std::uint64_t NUM_EVENTS = 20'000'000;

    OrderBook book;
    book.reserve(1'000'000);

    OrderId nextId = 1;

    std::vector<OrderId> activeBuyIds;
    std::vector<OrderId> activeSellIds;

    activeBuyIds.reserve(NUM_EVENTS / 2);
    activeSellIds.reserve(NUM_EVENTS / 2);

    // ------------------------------------------------------------
    // Seed the book with initial liquidity
    // ------------------------------------------------------------

    for (int i = 0; i < 1000; ++i) {

        const OrderId buyId = nextId++;

        book.submitOrder({
            .id = buyId,
            .price = 10000 - (i % 50),
            .side = Side::Buy,
            .quantity = 100,
            .type = OrderType::Limit
        });

        activeBuyIds.push_back(buyId);

        const OrderId sellId = nextId++;

        book.submitOrder({
            .id = sellId,
            .price = 10100 + (i % 50),
            .side = Side::Sell,
            .quantity = 100,
            .type = OrderType::Limit
        });

        activeSellIds.push_back(sellId);
    }

    std::size_t buyCancelIndex = 0;
    std::size_t sellCancelIndex = 0;

    // ------------------------------------------------------------
    // Main profiling workload
    // ------------------------------------------------------------

    for (std::uint64_t i = 0; i < NUM_EVENTS; ++i) {

        const int operation = i % 100;

        // ========================================================
        // 60% RESTING LIMIT ORDERS
        // ========================================================

        if (operation < 60) {

            if (i % 2 == 0) {

                const OrderId id = nextId++;

                if (book.submitOrder({
                    .id = id,
                    .price = 9950 - static_cast<Price>(i % 20),
                    .side = Side::Buy,
                    .quantity = 100,
                    .type = OrderType::Limit
                })) {
                    activeBuyIds.push_back(id);
                }
            }
            else {

                const OrderId id = nextId++;

                if (book.submitOrder({
                    .id = id,
                    .price = 10150 + static_cast<Price>(i % 20),
                    .side = Side::Sell,
                    .quantity = 100,
                    .type = OrderType::Limit
                })) {
                    activeSellIds.push_back(id);
                }
            }
        }

        // ========================================================
        // 15% CROSSING LIMIT ORDERS
        // ========================================================

        else if (operation < 75) {

            if (i % 2 == 0) {

                book.submitOrder({
                    .id = nextId++,
                    .price = 10200,
                    .side = Side::Buy,
                    .quantity = 50,
                    .type = OrderType::Limit
                });
            }
            else {

                book.submitOrder({
                    .id = nextId++,
                    .price = 9900,
                    .side = Side::Sell,
                    .quantity = 50,
                    .type = OrderType::Limit
                });
            }
        }

        // ========================================================
        // 10% MARKET ORDERS
        // ========================================================

        else if (operation < 85) {

            const Side side =
                (i % 2 == 0)
                    ? Side::Buy
                    : Side::Sell;

            book.submitOrder({
                .id = nextId++,
                .price = 0,
                .side = side,
                .quantity = 50,
                .type = OrderType::Market
            });
        }

        // ========================================================
        // 10% CANCELS
        // ========================================================

        else if (operation < 95) {

            if (i % 2 == 0) {

                while (buyCancelIndex < activeBuyIds.size()) {

                    const OrderId id =
                        activeBuyIds[buyCancelIndex++];

                    if (book.cancelOrder(id)) {
                        break;
                    }
                }
            }
            else {

                while (sellCancelIndex < activeSellIds.size()) {

                    const OrderId id =
                        activeSellIds[sellCancelIndex++];

                    if (book.cancelOrder(id)) {
                        break;
                    }
                }
            }
        }

        // ========================================================
        // 5% MODIFIES
        // ========================================================

        else {

            if (i % 2 == 0) {

                for (auto it = activeBuyIds.rbegin();
                     it != activeBuyIds.rend();
                     ++it) {

                    auto order = book.getOrder(*it);

                    if (order.has_value()) {

                        book.modifyOrder(
                            *it,
                            order->price,
                            50
                        );

                        break;
                    }
                }
            }
            else {

                for (auto it = activeSellIds.rbegin();
                     it != activeSellIds.rend();
                     ++it) {

                    auto order = book.getOrder(*it);

                    if (order.has_value()) {

                        book.modifyOrder(
                            *it,
                            order->price,
                            50
                        );

                        break;
                    }
                }
            }
        }

        // Trade reporting isn't what we're profiling here.
        // Keep memory usage bounded.
        if (book.trades().size() > 10'000) {
            book.clearTrades();
        }
    }

    return 0;
}