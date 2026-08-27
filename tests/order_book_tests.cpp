#include <gtest/gtest.h>

#include "order_book.h"

TEST(OrderBookTest, EmptyBookHasNoBestBid)
{
    OrderBook book;

    EXPECT_FALSE(book.bestBid().has_value());
}

TEST(OrderBookTest, EmptyBookHasNoBestAsk)
{
    OrderBook book;

    EXPECT_FALSE(book.bestAsk().has_value());
}

TEST(OrderBookTest, NonCrossingLimitBuyRestsInBook)
{
    OrderBook book;

    EXPECT_TRUE(book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    }));

    ASSERT_TRUE(book.bestBid().has_value());
    EXPECT_EQ(book.bestBid().value(), 10000);

    EXPECT_FALSE(book.bestAsk().has_value());
}

TEST(OrderBookTest, NonCrossingLimitSellRestsInBook)
{
    OrderBook book;

    EXPECT_TRUE(book.submitOrder({
        .id = 1,
        .price = 10500,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    }));

    ASSERT_TRUE(book.bestAsk().has_value());
    EXPECT_EQ(book.bestAsk().value(), 10500);

    EXPECT_FALSE(book.bestBid().has_value());
}

TEST(OrderBookTest, HighestBuyPriceIsBestBid)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10200,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 3,
        .price = 10100,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    ASSERT_TRUE(book.bestBid().has_value());
    EXPECT_EQ(book.bestBid().value(), 10200);
}

TEST(OrderBookTest, LowestSellPriceIsBestAsk)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10500,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10300,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 3,
        .price = 10400,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    ASSERT_TRUE(book.bestAsk().has_value());
    EXPECT_EQ(book.bestAsk().value(), 10300);
}

TEST(OrderBookTest, DuplicateRestingOrderIdIsRejected)
{
    OrderBook book;

    EXPECT_TRUE(book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    }));

    EXPECT_FALSE(book.submitOrder({
        .id = 1,
        .price = 9900,
        .side = Side::Buy,
        .quantity = 200,
        .type = OrderType::Limit
    }));

    ASSERT_TRUE(book.bestBid().has_value());
    EXPECT_EQ(book.bestBid().value(), 10000);
}

TEST(OrderBookTest, CancelRemovesRestingOrder)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    EXPECT_TRUE(book.cancelOrder(1));
    EXPECT_FALSE(book.bestBid().has_value());
}

TEST(OrderBookTest, CancelUnknownOrderReturnsFalse)
{
    OrderBook book;

    EXPECT_FALSE(book.cancelOrder(999));
}

TEST(OrderBookTest, CancelBestBidRevealsNextPriceLevel)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10200,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10100,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    EXPECT_TRUE(book.cancelOrder(1));

    ASSERT_TRUE(book.bestBid().has_value());
    EXPECT_EQ(book.bestBid().value(), 10100);
}

TEST(OrderBookTest, CrossingLimitBuyConsumesBestAsk)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    EXPECT_FALSE(book.bestAsk().has_value());
    EXPECT_FALSE(book.bestBid().has_value());
}

TEST(OrderBookTest, CrossingLimitSellConsumesBestBid)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    EXPECT_FALSE(book.bestBid().has_value());
    EXPECT_FALSE(book.bestAsk().has_value());
}

TEST(OrderBookTest, LimitBuyDoesNotCrossAskAboveLimit)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10100,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    ASSERT_TRUE(book.bestBid().has_value());
    ASSERT_TRUE(book.bestAsk().has_value());

    EXPECT_EQ(book.bestBid().value(), 10000);
    EXPECT_EQ(book.bestAsk().value(), 10100);
}

TEST(OrderBookTest, PartialCrossLeavesRestingLimitRemainder)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 50,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    EXPECT_FALSE(book.bestAsk().has_value());

    ASSERT_TRUE(book.bestBid().has_value());
    EXPECT_EQ(book.bestBid().value(), 10000);

    EXPECT_TRUE(book.cancelOrder(2));
}

TEST(OrderBookTest, MarketBuyConsumesBestAsk)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 0,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Market
    });

    EXPECT_FALSE(book.bestAsk().has_value());
    EXPECT_FALSE(book.bestBid().has_value());
}

TEST(OrderBookTest, MarketBuyConsumesMultipleAskLevels)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 50,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10100,
        .side = Side::Sell,
        .quantity = 70,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 3,
        .price = 10200,
        .side = Side::Sell,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 4,
        .price = 0,
        .side = Side::Buy,
        .quantity = 120,
        .type = OrderType::Market
    });

    ASSERT_TRUE(book.bestAsk().has_value());
    EXPECT_EQ(book.bestAsk().value(), 10200);
}

TEST(OrderBookTest, MarketSellConsumesMultipleBidLevels)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10200,
        .side = Side::Buy,
        .quantity = 50,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10100,
        .side = Side::Buy,
        .quantity = 70,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 3,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 4,
        .price = 0,
        .side = Side::Sell,
        .quantity = 120,
        .type = OrderType::Market
    });

    ASSERT_TRUE(book.bestBid().has_value());
    EXPECT_EQ(book.bestBid().value(), 10000);
}

TEST(OrderBookTest, UnfilledMarketOrderDoesNotRestInBook)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 0,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Market
    });

    EXPECT_FALSE(book.bestBid().has_value());
    EXPECT_FALSE(book.bestAsk().has_value());

    // Market order never became a resting order.
    EXPECT_FALSE(book.cancelOrder(1));
}

TEST(OrderBookTest, ZeroQuantityOrderIsRejected)
{
    OrderBook book;

    EXPECT_FALSE(book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 0,
        .type = OrderType::Limit
    }));

    EXPECT_FALSE(book.bestBid().has_value());
}

TEST(OrderBookTest, PartialFillUpdatesRemainingQuantity)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 50,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    auto order = book.getOrder(2);

    ASSERT_TRUE(order.has_value());
    EXPECT_EQ(order->quantity, 50);
}

TEST(OrderBookTest, QuantityAtPriceSumsOrders)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 250,
        .type = OrderType::Limit
    });

    EXPECT_EQ(
        book.quantityAtPrice(Side::Buy, 10000),
        350
    );
}

TEST(OrderBookTest, OrdersAtSamePriceMatchInFIFOOrder)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 50,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 70,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 3,
        .price = 0,
        .side = Side::Buy,
        .quantity = 60,
        .type = OrderType::Market
    });

    // Order 1 arrived first, so it should be fully consumed.
    EXPECT_FALSE(book.getOrder(1).has_value());

    // Order 2 should have only 10 shares consumed.
    auto secondOrder = book.getOrder(2);

    ASSERT_TRUE(secondOrder.has_value());
    EXPECT_EQ(secondOrder->quantity, 60);

    EXPECT_EQ(
        book.quantityAtPrice(Side::Sell, 10000),
        60
    );
}

TEST(OrderBookTest, QuantityReductionKeepsOrder)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    EXPECT_TRUE(book.modifyOrder(1, 10000, 60));

    auto order = book.getOrder(1);

    ASSERT_TRUE(order.has_value());
    EXPECT_EQ(order->quantity, 60);
}

TEST(OrderBookTest, QuantityIncreaseLosesFIFOPosition)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 50,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 50,
        .type = OrderType::Limit
    });

    // Order 1 loses its original queue position.
    EXPECT_TRUE(book.modifyOrder(1, 10000, 100));

    book.submitOrder({
        .id = 3,
        .price = 0,
        .side = Side::Buy,
        .quantity = 50,
        .type = OrderType::Market
    });

    // Order 2 should now execute first.
    EXPECT_FALSE(book.getOrder(2).has_value());

    auto order1 = book.getOrder(1);

    ASSERT_TRUE(order1.has_value());
    EXPECT_EQ(order1->quantity, 100);
}

TEST(OrderBookTest, MatchingProducesTradeRecord)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 50,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10100,
        .side = Side::Buy,
        .quantity = 50,
        .type = OrderType::Limit
    });

    ASSERT_EQ(book.trades().size(), 1);

    const auto& trade = book.trades()[0];

    EXPECT_EQ(trade.restingOrderId, 1);
    EXPECT_EQ(trade.aggressingOrderId, 2);
    EXPECT_EQ(trade.price, 10000);
    EXPECT_EQ(trade.quantity, 50);
}

TEST(OrderBookTest, OneAggressorCanProduceMultipleTrades)
{
    OrderBook book;

    book.submitOrder({
        .id = 1,
        .price = 10000,
        .side = Side::Sell,
        .quantity = 40,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 2,
        .price = 10100,
        .side = Side::Sell,
        .quantity = 60,
        .type = OrderType::Limit
    });

    book.submitOrder({
        .id = 3,
        .price = 10100,
        .side = Side::Buy,
        .quantity = 100,
        .type = OrderType::Limit
    });

    ASSERT_EQ(book.trades().size(), 2);

    EXPECT_EQ(book.trades()[0].restingOrderId, 1);
    EXPECT_EQ(book.trades()[0].quantity, 40);
    EXPECT_EQ(book.trades()[0].price, 10000);

    EXPECT_EQ(book.trades()[1].restingOrderId, 2);
    EXPECT_EQ(book.trades()[1].quantity, 60);
    EXPECT_EQ(book.trades()[1].price, 10100);
}