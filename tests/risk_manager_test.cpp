#include <gtest/gtest.h>
#include <limits>
#include "../risk-manager/risk_manager.h"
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
// SimpleRiskManager: basic approval
// ---------------------------------------------------------------------------

TEST(risk_manager_test, ApprovesOrderWellWithinLimits) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, 10, 10)));
}

TEST(risk_manager_test, ApprovesSellOrdersSameAsBuy) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::SELL, 10, 10)));
    EXPECT_FALSE(rm.approve(makeOrder(2, "AAPL", Side::SELL, 10, kMaxQty + 1)));
    EXPECT_FALSE(rm.approve(makeOrder(3, "AAPL", Side::SELL, kMaxPrice + 1, 10)));
}

// ---------------------------------------------------------------------------
// SimpleRiskManager: exact limits (boundaries are inclusive)
// ---------------------------------------------------------------------------

TEST(risk_manager_test, ApprovesQuantityExactlyAtLimit) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, 10, kMaxQty)));
}

TEST(risk_manager_test, RejectsQuantityOneOverLimit) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(1, "AAPL", Side::BUY, 10, kMaxQty + 1)));
}

TEST(risk_manager_test, ApprovesPriceExactlyAtLimit) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, kMaxPrice, 10)));
}

TEST(risk_manager_test, RejectsPriceOneOverLimit) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(1, "AAPL", Side::BUY, kMaxPrice + 1, 10)));
}

TEST(risk_manager_test, ApprovesBothValuesExactlyAtLimit) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, kMaxPrice, kMaxQty)));
}

TEST(risk_manager_test, RejectsBothValuesOverLimit) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(1, "AAPL", Side::BUY, kMaxPrice + 1, kMaxQty + 1)));
}

// ---------------------------------------------------------------------------
// SimpleRiskManager: malformed orders
// ---------------------------------------------------------------------------

TEST(risk_manager_test, RejectsEmptySymbol) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(1, "", Side::BUY, 10, 10)));
}

TEST(risk_manager_test, RejectsZeroOrderId) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(0, "AAPL", Side::BUY, 10, 10)));
}

TEST(risk_manager_test, ApprovesMaxOrderId) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(std::numeric_limits<OrderId>::max(), "AAPL", Side::BUY, 10, 10)));
}

TEST(risk_manager_test, WhitespaceSymbolIsCurrentlyAccepted) {
    // Only "" is rejected; a whitespace-only symbol passes validation.
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, " ", Side::BUY, 10, 10)));
}

TEST(risk_manager_test, ZeroQuantityIsCurrentlyAccepted) {
    // validate_order only rejects quantity < 0, so a 0-qty order passes.
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, 10, 0)));
}

TEST(risk_manager_test, ZeroPriceIsCurrentlyAccepted) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, 0, 10)));
}

TEST(risk_manager_test, RejectsNegativePrice) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(1, "AAPL", Side::BUY, -1, 10)));
    EXPECT_FALSE(rm.approve(makeOrder(2, "AAPL", Side::BUY, std::numeric_limits<Price>::min(), 10)));
}

TEST(risk_manager_test, RejectsNegativeQuantity) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(1, "AAPL", Side::BUY, 10, -1)));
    EXPECT_FALSE(rm.approve(makeOrder(2, "AAPL", Side::BUY, 10, std::numeric_limits<Quantity>::min())));
}

TEST(risk_manager_test, MalformedOrderRejectedEvenWhenWithinLimits) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_FALSE(rm.approve(makeOrder(0, "", Side::BUY, 1, 1)));
}

// ---------------------------------------------------------------------------
// SimpleRiskManager: unusual limit configurations
// ---------------------------------------------------------------------------

TEST(risk_manager_test, ConstructorThrowsOnZeroLimits) {
    EXPECT_THROW(SimpleRiskManager(0, kMaxPrice), std::invalid_argument);
    EXPECT_THROW(SimpleRiskManager(kMaxQty, 0), std::invalid_argument);
    EXPECT_THROW(SimpleRiskManager(0, 0), std::invalid_argument);
}

TEST(risk_manager_test, ConstructorThrowsOnNegativeLimits) {
    EXPECT_THROW(SimpleRiskManager(-1, kMaxPrice), std::invalid_argument);
    EXPECT_THROW(SimpleRiskManager(kMaxQty, -1), std::invalid_argument);
    EXPECT_THROW(SimpleRiskManager(std::numeric_limits<Quantity>::min(), kMaxPrice), std::invalid_argument);
}

TEST(risk_manager_test, ConstructorAcceptsSmallestValidLimits) {
    EXPECT_NO_THROW(SimpleRiskManager(1, 1));
    SimpleRiskManager rm(1, 1);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, 1, 1)));
    EXPECT_FALSE(rm.approve(makeOrder(2, "AAPL", Side::BUY, 2, 1)));
    EXPECT_FALSE(rm.approve(makeOrder(3, "AAPL", Side::BUY, 1, 2)));
}

TEST(risk_manager_test, MaxLimitsApproveMaxValues) {
    constexpr Price kMaxP = std::numeric_limits<Price>::max();
    constexpr Quantity kMaxQ = std::numeric_limits<Quantity>::max();
    EXPECT_NO_THROW(SimpleRiskManager(kMaxQ, kMaxP));
    SimpleRiskManager rm(kMaxQ, kMaxP);
    EXPECT_TRUE(rm.approve(makeOrder(1, "AAPL", Side::BUY, kMaxP, kMaxQ)));
}

TEST(risk_manager_test, IsStatelessAcrossCalls) {
    // Approval must not depend on prior orders (no cumulative exposure tracking).
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    for (OrderId id = 1; id <= 5; ++id)
        EXPECT_TRUE(rm.approve(makeOrder(id, "AAPL", Side::BUY, kMaxPrice, kMaxQty)));
    EXPECT_FALSE(rm.approve(makeOrder(6, "AAPL", Side::BUY, kMaxPrice + 1, 1)));
    EXPECT_TRUE(rm.approve(makeOrder(7, "AAPL", Side::BUY, 1, 1)));
}

TEST(risk_manager_test, DuplicateOrderIdsAreNotCheckedByRiskManager) {
    SimpleRiskManager rm(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm.approve(makeOrder(1)));
    EXPECT_TRUE(rm.approve(makeOrder(1)));
}

// ---------------------------------------------------------------------------
// Polymorphism via IRiskManager
// ---------------------------------------------------------------------------

TEST(risk_manager_test, SimpleRiskManagerUsableThroughInterface) {
    std::unique_ptr<IRiskManager> rm = std::make_unique<SimpleRiskManager>(kMaxQty, kMaxPrice);
    EXPECT_TRUE(rm->approve(makeOrder(1, "AAPL", Side::BUY, 10, 10)));
    EXPECT_FALSE(rm->approve(makeOrder(2, "AAPL", Side::BUY, 10, kMaxQty + 1)));
}

TEST(risk_manager_test, FakeRiskManagerUsableThroughInterface) {
    std::unique_ptr<IRiskManager> rm = std::make_unique<FakeRiskManager>();
    EXPECT_FALSE(rm->approve(makeOrder()));
}

TEST(risk_manager_test, IsAbstractAndHasVirtualDestructor) {
    static_assert(std::is_abstract_v<IRiskManager>);
    static_assert(std::has_virtual_destructor_v<IRiskManager>);
    static_assert(std::is_base_of_v<IRiskManager, SimpleRiskManager>);
    static_assert(std::is_base_of_v<IRiskManager, FakeRiskManager>);
}

// ---------------------------------------------------------------------------
// FakeRiskManager
// ---------------------------------------------------------------------------

TEST(risk_manager_test, RejectsValidOrder) {
    FakeRiskManager fake;
    EXPECT_FALSE(fake.approve(makeOrder(1, "AAPL", Side::BUY, 1, 1)));
}

TEST(risk_manager_test, RejectsEverythingRegardlessOfInput) {
    FakeRiskManager fake;
    EXPECT_FALSE(fake.approve(makeOrder(1, "AAPL", Side::SELL, 0, 0)));
    EXPECT_FALSE(fake.approve(makeOrder(0, "", Side::BUY, 0, 0)));
    EXPECT_FALSE(fake.approve(makeOrder(std::numeric_limits<OrderId>::max(), "MSFT", Side::BUY,
                                        std::numeric_limits<Price>::max(),
                                        std::numeric_limits<Quantity>::max())));
}

