#include "order_book.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <vector>

using Clock = std::chrono::steady_clock;

struct LatencyStats {
    std::vector<std::uint64_t> restingLimit;
    std::vector<std::uint64_t> crossingLimit;
    std::vector<std::uint64_t> market;
    std::vector<std::uint64_t> cancel;
    std::vector<std::uint64_t> modify;
};

std::uint64_t percentile(
    std::vector<std::uint64_t> values,
    double p)
{
    if (values.empty()) {
        return 0;
    }

    std::sort(values.begin(), values.end());

    const std::size_t index =
        static_cast<std::size_t>(
            p * static_cast<double>(values.size() - 1)
        );

    return values[index];
}

void printLatencyStats(
    const char* name,
    const std::vector<std::uint64_t>& values)
{
    if (values.empty()) {
        return;
    }

    std::cout
        << name << '\n'
        << "  samples: " << values.size() << '\n'
        << "  p50:     " << percentile(values, 0.50) << " ns\n"
        << "  p99:     " << percentile(values, 0.99) << " ns\n"
        << "  p99.9:   " << percentile(values, 0.999) << " ns\n\n";
}

void seedBook(
    OrderBook& book,
    OrderId& nextId,
    std::vector<OrderId>& activeBuyIds,
    std::vector<OrderId>& activeSellIds)
{
    constexpr int ORDERS_PER_SIDE = 1000;

    for (int i = 0; i < ORDERS_PER_SIDE; ++i) {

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
}

int main()
{
    constexpr std::uint64_t THROUGHPUT_EVENTS = 10'000'000;
    constexpr std::uint64_t LATENCY_EVENTS    = 1'000'000;

    // ============================================================
    // 1. PURE THROUGHPUT RUN
    // ============================================================

    {
        OrderBook book;

        // Experimental optimization.
        // We will compare with/without this later.
        book.reserve(1'000'000);

        OrderId nextId = 1;

        std::vector<OrderId> activeBuyIds;
        std::vector<OrderId> activeSellIds;

        activeBuyIds.reserve(THROUGHPUT_EVENTS);
        activeSellIds.reserve(THROUGHPUT_EVENTS);

        seedBook(
            book,
            nextId,
            activeBuyIds,
            activeSellIds
        );

        std::size_t buyCancelIndex = 0;
        std::size_t sellCancelIndex = 0;

        const auto start = Clock::now();

        for (std::uint64_t i = 0; i < THROUGHPUT_EVENTS; ++i) {

            const int operation = i % 100;

            // ----------------------------------------------------
            // 60% resting limit orders
            // ----------------------------------------------------
            if (operation < 60) {

                const Side side =
                    (i % 2 == 0)
                        ? Side::Buy
                        : Side::Sell;

                if (side == Side::Buy) {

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

            // ----------------------------------------------------
            // 15% crossing limit orders
            // ----------------------------------------------------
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

            // ----------------------------------------------------
            // 10% market orders
            // ----------------------------------------------------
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

            // ----------------------------------------------------
            // 10% cancels
            // ----------------------------------------------------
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

            // ----------------------------------------------------
            // 5% modifies
            // ----------------------------------------------------
            else {

                if (i % 2 == 0 &&
                    !activeBuyIds.empty()) {

                    const OrderId id =
                        activeBuyIds.back();

                    book.modifyOrder(
                        id,
                        9940,
                        50
                    );
                }
                else if (!activeSellIds.empty()) {

                    const OrderId id =
                        activeSellIds.back();

                    book.modifyOrder(
                        id,
                        10160,
                        50
                    );
                }
            }

            if (book.trades().size() > 10'000) {
                book.clearTrades();
            }
        }

        const auto end = Clock::now();

        const double elapsed =
            std::chrono::duration<double>(
                end - start
            ).count();

        const double throughput =
            static_cast<double>(
                THROUGHPUT_EVENTS
            ) / elapsed;

        std::cout
            << "========== THROUGHPUT ==========\n";

        std::cout
            << "Events:     "
            << THROUGHPUT_EVENTS
            << '\n';

        std::cout
            << "Elapsed:    "
            << elapsed
            << " s\n";

        std::cout
            << "Throughput: "
            << throughput / 1'000'000.0
            << " M events/sec\n\n";
    }

    // ============================================================
    // 2. LATENCY RUN
    // ============================================================

    {
        OrderBook book;

        // Keep this consistent with throughput for now.
        book.reserve(1'000'000);

        OrderId nextId = 1;

        std::vector<OrderId> activeBuyIds;
        std::vector<OrderId> activeSellIds;

        activeBuyIds.reserve(LATENCY_EVENTS);
        activeSellIds.reserve(LATENCY_EVENTS);

        seedBook(
            book,
            nextId,
            activeBuyIds,
            activeSellIds
        );

        std::size_t buyCancelIndex = 0;
        std::size_t sellCancelIndex = 0;

        LatencyStats stats;

        stats.restingLimit.reserve(
            LATENCY_EVENTS * 60 / 100
        );

        stats.crossingLimit.reserve(
            LATENCY_EVENTS * 15 / 100
        );

        stats.market.reserve(
            LATENCY_EVENTS * 10 / 100
        );

        stats.cancel.reserve(
            LATENCY_EVENTS * 10 / 100
        );

        stats.modify.reserve(
            LATENCY_EVENTS * 5 / 100
        );

        for (std::uint64_t i = 0; i < LATENCY_EVENTS; ++i) {

            const int operation = i % 100;

            // ----------------------------------------------------
            // RESTING LIMIT
            // ----------------------------------------------------
            if (operation < 60) {

                const Side side =
                    (i % 2 == 0)
                        ? Side::Buy
                        : Side::Sell;

                const OrderId id = nextId++;

                const auto start = Clock::now();

                bool accepted = false;

                if (side == Side::Buy) {
                    accepted = book.submitOrder({
                        .id = id,
                        .price = 9950 - static_cast<Price>(i % 20),
                        .side = Side::Buy,
                        .quantity = 100,
                        .type = OrderType::Limit
                    });
                }
                else {
                    accepted = book.submitOrder({
                        .id = id,
                        .price = 10150 + static_cast<Price>(i % 20),
                        .side = Side::Sell,
                        .quantity = 100,
                        .type = OrderType::Limit
                    });
                }

                const auto end = Clock::now();

                const auto ns =
                    std::chrono::duration_cast<
                        std::chrono::nanoseconds
                    >(end - start).count();

                stats.restingLimit.push_back(
                    static_cast<std::uint64_t>(ns)
                );

                if (accepted) {

                    if (side == Side::Buy) {
                        activeBuyIds.push_back(id);
                    }
                    else {
                        activeSellIds.push_back(id);
                    }
                }
            }

            // ----------------------------------------------------
            // CROSSING LIMIT
            // ----------------------------------------------------
            else if (operation < 75) {

                const auto start = Clock::now();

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

                const auto end = Clock::now();

                const auto ns =
                    std::chrono::duration_cast<
                        std::chrono::nanoseconds
                    >(end - start).count();

                stats.crossingLimit.push_back(
                    static_cast<std::uint64_t>(ns)
                );
            }

            // ----------------------------------------------------
            // MARKET
            // ----------------------------------------------------
            else if (operation < 85) {

                const Side side =
                    (i % 2 == 0)
                        ? Side::Buy
                        : Side::Sell;

                const auto start = Clock::now();

                book.submitOrder({
                    .id = nextId++,
                    .price = 0,
                    .side = side,
                    .quantity = 50,
                    .type = OrderType::Market
                });

                const auto end = Clock::now();

                const auto ns =
                    std::chrono::duration_cast<
                        std::chrono::nanoseconds
                    >(end - start).count();

                stats.market.push_back(
                    static_cast<std::uint64_t>(ns)
                );
            }

            // ----------------------------------------------------
            // CANCEL
            // ----------------------------------------------------
            else if (operation < 95) {

                OrderId id = 0;

                if (i % 2 == 0) {

                    while (buyCancelIndex < activeBuyIds.size()) {

                        id =
                            activeBuyIds[buyCancelIndex++];

                        if (book.getOrder(id).has_value()) {
                            break;
                        }

                        id = 0;
                    }
                }
                else {

                    while (sellCancelIndex < activeSellIds.size()) {

                        id =
                            activeSellIds[sellCancelIndex++];

                        if (book.getOrder(id).has_value()) {
                            break;
                        }

                        id = 0;
                    }
                }

                if (id != 0) {

                    const auto start = Clock::now();

                    book.cancelOrder(id);

                    const auto end = Clock::now();

                    const auto ns =
                        std::chrono::duration_cast<
                            std::chrono::nanoseconds
                        >(end - start).count();

                    stats.cancel.push_back(
                        static_cast<std::uint64_t>(ns)
                    );
                }
            }

            // ----------------------------------------------------
            // MODIFY
            // ----------------------------------------------------
            else {

                OrderId id = 0;

                if (i % 2 == 0) {

                    for (auto it = activeBuyIds.rbegin();
                         it != activeBuyIds.rend();
                         ++it) {

                        if (book.getOrder(*it).has_value()) {
                            id = *it;
                            break;
                        }
                    }
                }
                else {

                    for (auto it = activeSellIds.rbegin();
                         it != activeSellIds.rend();
                         ++it) {

                        if (book.getOrder(*it).has_value()) {
                            id = *it;
                            break;
                        }
                    }
                }

                if (id != 0) {

                    const auto order =
                        book.getOrder(id);

                    if (order.has_value()) {

                        const auto start =
                            Clock::now();

                        book.modifyOrder(
                            id,
                            order->price,
                            50
                        );

                        const auto end =
                            Clock::now();

                        const auto ns =
                            std::chrono::duration_cast<
                                std::chrono::nanoseconds
                            >(end - start).count();

                        stats.modify.push_back(
                            static_cast<std::uint64_t>(ns)
                        );
                    }
                }
            }

            if (book.trades().size() > 10'000) {
                book.clearTrades();
            }
        }

        std::cout
            << "========== LATENCY ==========\n\n";

        printLatencyStats(
            "Resting limit",
            stats.restingLimit
        );

        printLatencyStats(
            "Crossing limit",
            stats.crossingLimit
        );

        printLatencyStats(
            "Market",
            stats.market
        );

        printLatencyStats(
            "Cancel",
            stats.cancel
        );

        printLatencyStats(
            "Modify",
            stats.modify
        );
    }

    return 0;
}