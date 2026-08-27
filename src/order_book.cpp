#include "order_book.h"
#include <algorithm>

bool OrderBook::submitOrder(Order order)
{
    if (order.quantity == 0) {
        return false;
    }

    // Only resting orders are in order_lookup_, but we still
    // don't want to accept a duplicate active order ID.
    if (order_lookup_.contains(order.id)) {
        return false;
    }

    if (order.side == Side::Buy) {
        matchBuy(order);
    }
    else {
        matchSell(order);
    }

    // Market orders never rest in the book.
    // Limit orders may leave an unfilled remainder.
    if (order.quantity > 0 &&
        order.type == OrderType::Limit) {

        addRestingOrder(order);
    }

    return true;
}

void OrderBook::matchBuy(Order& incoming)
{
    while (incoming.quantity > 0 && !asks_.empty()) {

        auto bestAskIt = asks_.begin();
        const Price bestAskPrice = bestAskIt->first;

        if (incoming.type == OrderType::Limit &&
            bestAskPrice > incoming.price) {
            break;
            }

        auto& orders = bestAskIt->second;

        while (incoming.quantity > 0 && !orders.empty()) {

            auto restingIt = orders.begin();

            Quantity matchedQuantity =
                std::min(incoming.quantity, restingIt->quantity);

            trades_.push_back({
                .restingOrderId = restingIt->id,
                .aggressingOrderId = incoming.id,
                .price = restingIt->price,
                .quantity = matchedQuantity
            });

            if (incoming.quantity >= restingIt->quantity) {

                incoming.quantity -= restingIt->quantity;

                order_lookup_.erase(restingIt->id);
                orders.erase(restingIt);
            }
            else {
                restingIt->quantity -= incoming.quantity;
                incoming.quantity = 0;
            }
        }

        if (orders.empty()) {
            asks_.erase(bestAskIt);
        }
    }
}

void OrderBook::matchSell(Order& incoming)
{
    while (incoming.quantity > 0 && !bids_.empty()) {

        auto bestBidIt = bids_.begin();
        const Price bestBidPrice = bestBidIt->first;

        // A limit sell cannot trade below its limit price.
        if (incoming.type == OrderType::Limit &&
            bestBidPrice < incoming.price) {
            break;
        }

        auto& orders = bestBidIt->second;

        while (incoming.quantity > 0 && !orders.empty()) {

            auto restingIt = orders.begin();

            Quantity matchedQuantity =
                std::min(incoming.quantity, restingIt->quantity);

            trades_.push_back({
                .restingOrderId = restingIt->id,
                .aggressingOrderId = incoming.id,
                .price = restingIt->price,
                .quantity = matchedQuantity
            });

            if (incoming.quantity >= restingIt->quantity) {

                incoming.quantity -= restingIt->quantity;

                order_lookup_.erase(restingIt->id);

                orders.erase(restingIt);
            }
            else {

                restingIt->quantity -= incoming.quantity;

                incoming.quantity = 0;
            }
        }

        if (orders.empty()) {
            bids_.erase(bestBidIt);
        }
    }
}

void OrderBook::addRestingOrder(const Order& order)
{
    if (order.side == Side::Buy) {

        auto& level = bids_[order.price];

        level.emplace_back(order);

        auto it = std::prev(level.end());

        order_lookup_.emplace(
            order.id,
            OrderLocation{
                order.side,
                order.price,
                it
            }
        );
    }
    else {

        auto& level = asks_[order.price];

        level.emplace_back(order);

        auto it = std::prev(level.end());

        order_lookup_.emplace(
            order.id,
            OrderLocation{
                order.side,
                order.price,
                it
            }
        );
    }
}

bool OrderBook::cancelOrder(OrderId orderId)
{
    auto lookupIt = order_lookup_.find(orderId);

    if (lookupIt == order_lookup_.end()) {
        return false;
    }

    auto [side, price, iter] = lookupIt->second;

    if (side == Side::Buy) {

        auto priceIt = bids_.find(price);

        priceIt->second.erase(iter);

        if (priceIt->second.empty()) {
            bids_.erase(priceIt);
        }
    }
    else {

        auto priceIt = asks_.find(price);

        priceIt->second.erase(iter);

        if (priceIt->second.empty()) {
            asks_.erase(priceIt);
        }
    }

    order_lookup_.erase(lookupIt);

    return true;
}

std::optional<Price> OrderBook::bestBid() const
{
    if (bids_.empty()) {
        return std::nullopt;
    }

    return bids_.begin()->first;
}

std::optional<Price> OrderBook::bestAsk() const
{
    if (asks_.empty()) {
        return std::nullopt;
    }

    return asks_.begin()->first;
}

std::optional<Order> OrderBook::getOrder(OrderId orderId) const
{
    auto it = order_lookup_.find(orderId);

    if (it == order_lookup_.end()) {
        return std::nullopt;
    }

    return *(it->second.iterator);
}

Quantity OrderBook::quantityAtPrice(Side side, Price price) const
{
    Quantity total = 0;

    if (side == Side::Buy) {
        auto it = bids_.find(price);

        if (it == bids_.end()) {
            return 0;
        }

        for (const auto& order : it->second) {
            total += order.quantity;
        }
    }
    else {
        auto it = asks_.find(price);

        if (it == asks_.end()) {
            return 0;
        }

        for (const auto& order : it->second) {
            total += order.quantity;
        }
    }

    return total;
}

bool OrderBook::modifyOrder(
    OrderId orderId,
    Price newPrice,
    Quantity newQuantity)
{
    auto lookupIt = order_lookup_.find(orderId);

    if (lookupIt == order_lookup_.end()) {
        return false;
    }

    auto& location = lookupIt->second;
    auto& existingOrder = *location.iterator;

    if (newQuantity == 0) {
        return cancelOrder(orderId);
    }

    if (newPrice == existingOrder.price &&
        newQuantity <= existingOrder.quantity) {

        existingOrder.quantity = newQuantity;
        return true;
        }

    Order replacement{
        .id = existingOrder.id,
        .price = newPrice,
        .side = existingOrder.side,
        .quantity = newQuantity,
        .type = existingOrder.type
    };

    cancelOrder(orderId);

    return submitOrder(replacement);
}

const std::vector<Trade>& OrderBook::trades() const
{
    return trades_;
}

void OrderBook::clearTrades()
{
    trades_.clear();
}

void OrderBook::reserve(std::size_t orderCount)
{
    order_lookup_.reserve(orderCount);
}