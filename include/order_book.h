#pragma once

#include "order.h"
#include "trade.h"

#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>

class OrderBook {
public:
    bool submitOrder(Order order);

    bool cancelOrder(OrderId orderId);

    bool modifyOrder(OrderId orderId, Price newPrice, Quantity newQuantity);

    std::optional<Price> bestBid() const;
    std::optional<Price> bestAsk() const;

    std::optional<Order> getOrder(OrderId orderId) const;
    Quantity quantityAtPrice(Side side, Price price) const;

    const std::vector<Trade>& trades() const;
    void clearTrades();

    void reserve(std::size_t orderCount);

private:
    using OrderQueue = std::list<Order>;

    struct OrderLocation {
        Side side;
        Price price;
        OrderQueue::iterator iterator;
    };

    std::map<Price, OrderQueue, std::greater<Price>> bids_;
    std::map<Price, OrderQueue> asks_;

    std::unordered_map<OrderId, OrderLocation> order_lookup_;

    std::vector<Trade> trades_;

    void matchBuy(Order& incoming);
    void matchSell(Order& incoming);

    void addRestingOrder(const Order& order);
};