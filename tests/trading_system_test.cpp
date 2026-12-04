#include <gtest/gtest.h> 

#include "../market_data/market_data.h"
#include "../order_repository/order_repository.h"
#include "../risk-manager/risk_manager.h"
#include "../execution_engine/execution_engine.h"
#include "../portfolio/portfolio.h"
#include "../trading_system.h"


namespace {
constexpr Quantity kMaxQty = 100;
constexpr Price kMaxPrice = 40;

Order makeOrder(OrderId id = 1, const std::string& sym = "AAPL",
                Side side = Side::BUY, Price price = 10, Quantity qty = 10) {
    return Order{id, sym, side, price, qty};
}
} // namespace
// ---------------------------------------------------------------------------
// TradingSystem
// ---------------------------------------------------------------------------

TEST(trading_system_test, DelegatesToSimpleRiskManager) {
    SimpleRiskManager simple(kMaxQty, kMaxPrice);
    TradingSystem system(&simple);

    EXPECT_FALSE(system.place(Order{1, "AAPL", Side::BUY, 39, 101}));  // qty over
    EXPECT_FALSE(system.place(Order{2, "AAPL", Side::BUY, 41, 99}));   // price over
    EXPECT_TRUE(system.place(Order{3, "AAPL", Side::BUY, 39, 99}));
}

TEST(trading_system_test, DelegatesBoundaryOrdersToSimpleRiskManager) {
    SimpleRiskManager simple(kMaxQty, kMaxPrice);
    TradingSystem system(&simple);

    EXPECT_TRUE(system.place(makeOrder(1, "AAPL", Side::BUY, kMaxPrice, kMaxQty)));
    EXPECT_FALSE(system.place(makeOrder(2, "AAPL", Side::BUY, kMaxPrice + 1, kMaxQty)));
    EXPECT_FALSE(system.place(makeOrder(3, "", Side::BUY, 1, 1)));
    EXPECT_FALSE(system.place(makeOrder(0, "AAPL", Side::BUY, 1, 1)));
}

TEST(trading_system_test, FakeRiskManagerCanBeSubstituted) {
    FakeRiskManager fake;
    TradingSystem system(&fake);

    EXPECT_FALSE(system.place(Order{1, "AAPL", Side::BUY, 101, 39}));
    EXPECT_FALSE(system.place(Order{2, "AAPL", Side::BUY, 99, 41}));
    EXPECT_FALSE(system.place(Order{3, "AAPL", Side::BUY, 1, 1}));
}

TEST(trading_system_test, SameOrderGetsDifferentResultsUnderDifferentPolicies) {
    Order order = makeOrder(1, "AAPL", Side::BUY, 10, 10);

    SimpleRiskManager simple(kMaxQty, kMaxPrice);
    FakeRiskManager fake;
    TradingSystem simpleSystem(&simple);
    TradingSystem fakeSystem(&fake);

    EXPECT_TRUE(simpleSystem.place(order));
    EXPECT_FALSE(fakeSystem.place(order));
}

TEST(trading_system_test, OwnsCopyOfRiskManager) {
    // TradingSystem copies the policy into its own unique_ptr, so it must keep
    // working after the original risk manager goes out of scope.
    std::unique_ptr<TradingSystem> system;
    {
        SimpleRiskManager simple(kMaxQty, kMaxPrice);
        system = std::make_unique<TradingSystem>(&simple);
    }
    EXPECT_TRUE(system->place(makeOrder(1, "AAPL", Side::BUY, 10, 10)));
    EXPECT_FALSE(system->place(makeOrder(2, "AAPL", Side::BUY, 10, kMaxQty + 1)));
}

TEST(trading_system_test, IsNotCopyable) {
    // unique_ptr member makes TradingSystem non-copyable. (The user-declared
    // destructor also suppresses the implicit move constructor.)
    static_assert(!std::is_copy_constructible_v<TradingSystem>);
    static_assert(!std::is_copy_assignable_v<TradingSystem>);
}

TEST(trading_system_test, TakesOwnershipOfRawSimpleRiskManagerPointer) {
    TradingSystem system(new SimpleRiskManager(kMaxQty, kMaxPrice));
    EXPECT_TRUE(system.place(makeOrder(1, "AAPL", Side::BUY, kMaxPrice, kMaxQty)));
    EXPECT_FALSE(system.place(makeOrder(2, "AAPL", Side::BUY, kMaxPrice + 1, 1)));
    // No delete here: TradingSystem's unique_ptr frees it (ASan/leaks would flag otherwise).
}

TEST(trading_system_test, TakesOwnershipOfRawFakeRiskManagerPointer) {
    TradingSystem system(new FakeRiskManager());
    EXPECT_FALSE(system.place(makeOrder()));
}

TEST(trading_system_test, placeIsRepeatable) {
    SimpleRiskManager simple(kMaxQty, kMaxPrice);
    TradingSystem system(&simple);
    Order order = makeOrder();
    for (int i = 0; i < 100; ++i)
        EXPECT_TRUE(system.place(order));
}

TEST(trading_system_test, MaximumValue) {
    SimpleRiskManager simple{std::numeric_limits<Quantity>::max(), std::numeric_limits<Price>::max()}; 
}

TEST(execution_engine_test, test_1) {
    SimpleRiskManager simple(100, 100); 
    TradingSystem system(&simple);
    
    system.publish(Quote{"APPL", 10, 11, 1});
    auto fill = system.place(Order{1, "APPL", Side::BUY, 12, 5, Type::LIMIT}); 
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill.value().symbol, "APPL"); 
    EXPECT_EQ(fill.value().side, Side::BUY);
    EXPECT_EQ(fill.value().price, 12);
    EXPECT_EQ(fill.value().quantity, 5);
    EXPECT_EQ(fill.value().orderid, 1);
    EXPECT_EQ(fill.value().quote_sequence, 1); 
}