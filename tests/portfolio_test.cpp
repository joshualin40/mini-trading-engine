#include <gtest/gtest.h>
#include "../portfolio/portfolio.h"

#include <limits>

namespace {
Fill makeFill(const std::string& sym = "AAPL", Side side = Side::BUY,
              Price price = 100, Quantity qty = 10,
              OrderId id = 1, int seq = 1) {
    return Fill{sym, side, price, qty, id, seq};
}

constexpr int64_t kMax = std::numeric_limits<int64_t>::max();
constexpr int64_t kMin = std::numeric_limits<int64_t>::min();

// Asserts that `fill` is rejected: the portfolio must be byte-for-byte the
// same afterwards (no new symbol entry, no partial update to qty or cash).
void expectRejected(Portfolio& portfolio, const Fill& fill) {
    const CashFlow cash_before = portfolio.getTotalCash();
    const auto pos_before = portfolio.getPosition(fill.symbol);

    EXPECT_FALSE(portfolio.applyFill(fill));

    EXPECT_EQ(portfolio.getTotalCash(), cash_before);
    const auto pos_after = portfolio.getPosition(fill.symbol);
    ASSERT_EQ(pos_after.has_value(), pos_before.has_value())
        << "rejected fill must not create (or remove) a position entry";
    if (pos_before) {
        EXPECT_EQ(pos_after->quantity, pos_before->quantity);
        EXPECT_EQ(pos_after->cash_flow, pos_before->cash_flow);
    }
}
} // namespace

// ---------------------------------------------------------------------------
// Initial state
// ---------------------------------------------------------------------------

TEST(portfolio_test, StartsWithZeroCash) {
    Portfolio portfolio;
    EXPECT_EQ(portfolio.getTotalCash(), 0);
}

TEST(portfolio_test, UnknownSymbolHasNoPosition) {
    Portfolio portfolio;
    EXPECT_FALSE(portfolio.getPosition("AAPL").has_value());
}

// ---------------------------------------------------------------------------
// Single fills
// ---------------------------------------------------------------------------

TEST(portfolio_test, BuyCreatesLongPosition) {
    Portfolio portfolio; 
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 10);
    EXPECT_EQ(pos->cash_flow, -1000);
}

TEST(portfolio_test, BuyDecreasesTotalCash) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    EXPECT_EQ(portfolio.getTotalCash(), -1000);
}

TEST(portfolio_test, SellCreatesShortPosition) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 100, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, -10);
    EXPECT_EQ(pos->cash_flow, 1000);
}

TEST(portfolio_test, SellIncreasesTotalCash) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 100, 10)));
    EXPECT_EQ(portfolio.getTotalCash(), 1000);
}

// ---------------------------------------------------------------------------
// Multiple fills, same symbol
// ---------------------------------------------------------------------------

TEST(portfolio_test, MultipleBuysAccumulate) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 110, 5)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 15);
    EXPECT_EQ(pos->cash_flow, -(1000 + 550));
    EXPECT_EQ(portfolio.getTotalCash(), -1550);
}

TEST(portfolio_test, PartialSellReducesPosition) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 120, 4)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 6);
    EXPECT_EQ(pos->cash_flow, -1000 + 480);
}

TEST(portfolio_test, RoundTripAtProfitLeavesFlatPositionWithGain) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 105, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 0);
    EXPECT_EQ(pos->cash_flow, 50);
    EXPECT_EQ(portfolio.getTotalCash(), 50);
}

TEST(portfolio_test, RoundTripAtLossLeavesFlatPositionWithLoss) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 90, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 0);
    EXPECT_EQ(pos->cash_flow, -100);
    EXPECT_EQ(portfolio.getTotalCash(), -100);
}

TEST(portfolio_test, FlatPositionIsStillReported) {
    // Once a symbol has traded, it stays in the portfolio even at zero quantity.
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 100, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 0);
    EXPECT_EQ(pos->cash_flow, 0);
}

TEST(portfolio_test, SellingMoreThanHeldFlipsToShort) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 5)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 100, 8)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, -3);
    EXPECT_EQ(pos->cash_flow, 300);
}

TEST(portfolio_test, CoveringShortReturnsToFlat) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 95, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 0);
    EXPECT_EQ(pos->cash_flow, 50);
    EXPECT_EQ(portfolio.getTotalCash(), 50);
}

// ---------------------------------------------------------------------------
// Multiple symbols
// ---------------------------------------------------------------------------

TEST(portfolio_test, SymbolsAreTrackedIndependently) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("MSFT", Side::SELL, 200, 3)));

    auto aapl = portfolio.getPosition("AAPL");
    auto msft = portfolio.getPosition("MSFT");
    ASSERT_TRUE(aapl.has_value());
    ASSERT_TRUE(msft.has_value());

    EXPECT_EQ(aapl->quantity, 10);
    EXPECT_EQ(aapl->cash_flow, -1000);
    EXPECT_EQ(msft->quantity, -3);
    EXPECT_EQ(msft->cash_flow, 600);
}

TEST(portfolio_test, TotalCashIsSumOfAllSymbolCashFlows) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("MSFT", Side::SELL, 200, 3)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("GOOG", Side::BUY, 50, 4)));

    CashFlow sum = portfolio.getPosition("AAPL")->cash_flow
                 + portfolio.getPosition("MSFT")->cash_flow
                 + portfolio.getPosition("GOOG")->cash_flow;
    EXPECT_EQ(portfolio.getTotalCash(), sum);
    EXPECT_EQ(portfolio.getTotalCash(), -1000 + 600 - 200);
}

TEST(portfolio_test, FillOnOneSymbolDoesNotCreateOthers) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    EXPECT_FALSE(portfolio.getPosition("MSFT").has_value());
}

TEST(portfolio_test, SymbolLookupIsCaseSensitive) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));
    EXPECT_FALSE(portfolio.getPosition("aapl").has_value());
}

// ---------------------------------------------------------------------------
// Value semantics / const access
// ---------------------------------------------------------------------------

TEST(portfolio_test, ReturnedPositionIsACopy) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    pos->quantity = 999;

    EXPECT_EQ(portfolio.getPosition("AAPL")->quantity, 10);
}

TEST(portfolio_test, QueriesWorkOnConstPortfolio) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));

    const Portfolio& view = portfolio;
    EXPECT_EQ(view.getTotalCash(), -1000);
    ASSERT_TRUE(view.getPosition("AAPL").has_value());
    EXPECT_EQ(view.getPosition("AAPL")->quantity, 10);
}

// ---------------------------------------------------------------------------
// Integration with ExecutionEngine
// ---------------------------------------------------------------------------

TEST(portfolio_test, AppliesFillFromExecutionEngine) {
    ExecutionEngine engine;
    ASSERT_TRUE(engine.addQuote(Quote{"AAPL", 99, 101, 1}));

    auto fill = engine.execute(Order{1, "AAPL", Side::BUY, 101, 10});
    ASSERT_TRUE(fill.has_value());

    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(*fill));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 10);
    EXPECT_EQ(pos->cash_flow, -1010);  // filled at the ask
    EXPECT_EQ(portfolio.getTotalCash(), -1010);
}

// ---------------------------------------------------------------------------
// Invalid fill values
// ---------------------------------------------------------------------------

TEST(portfolio_test, RejectsZeroQuantity) {
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::BUY, 100, 0));
}

TEST(portfolio_test, RejectsNegativeQuantityBuy) {
    // A negative BUY would silently act like a SELL.
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::BUY, 100, -10));
}

TEST(portfolio_test, RejectsNegativeQuantitySell) {
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::SELL, 100, -10));
}

TEST(portfolio_test, RejectsMinQuantity) {
    // INT64_MIN cannot be negated, so it must never reach the arithmetic.
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::SELL, 1, kMin));
}

TEST(portfolio_test, RejectsZeroPrice) {
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::BUY, 0, 10));
}

TEST(portfolio_test, RejectsNegativePrice) {
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::SELL, -100, 10));
}

TEST(portfolio_test, RejectsInvalidSide) {
    // Currently anything that isn't BUY falls into the SELL branch.
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::INVALID, 100, 10));
}

TEST(portfolio_test, RejectsEmptySymbol) {
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("", Side::BUY, 100, 10));
}

TEST(portfolio_test, InvalidFillDoesNotDisturbExistingPosition) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));

    expectRejected(portfolio, makeFill("AAPL", Side::SELL, 100, -5));
    expectRejected(portfolio, makeFill("AAPL", Side::BUY, 0, 5));
    expectRejected(portfolio, makeFill("AAPL", Side::INVALID, 100, 5));

    EXPECT_EQ(portfolio.getPosition("AAPL")->quantity, 10);
    EXPECT_EQ(portfolio.getTotalCash(), -1000);
}

TEST(portfolio_test, ValidFillAfterRejectedFillStillApplies) {
    Portfolio portfolio;
    EXPECT_FALSE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 0)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 10);
    EXPECT_EQ(portfolio.getTotalCash(), -1000);
}

// ---------------------------------------------------------------------------
// Overflow
// ---------------------------------------------------------------------------

TEST(portfolio_test, AcceptsLargeNotionalThatFits) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 1'000'000, 1'000'000)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 1'000'000);
    EXPECT_EQ(pos->cash_flow, -1'000'000'000'000);
}

TEST(portfolio_test, AcceptsMaxQuantityAtPriceOne) {
    // Boundary: qty * price == INT64_MAX exactly, no overflow.
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 1, kMax)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, kMax);
    EXPECT_EQ(pos->cash_flow, -kMax);
    EXPECT_EQ(portfolio.getTotalCash(), -kMax);
}

TEST(portfolio_test, RejectsNotionalOverflowOnBuy) {
    // price * quantity does not fit in int64.
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::BUY, kMax, 2));
}

TEST(portfolio_test, RejectsNotionalOverflowOnSell) {
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::SELL, 2, kMax));
}

TEST(portfolio_test, RejectsNotionalOverflowJustPastBoundary) {
    // (INT64_MAX / 2 + 1) * 2 == INT64_MAX + 1.
    Portfolio portfolio;
    expectRejected(portfolio, makeFill("AAPL", Side::BUY, kMax / 2 + 1, 2));
}

TEST(portfolio_test, RejectsLongQuantityOverflow) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 1, kMax)));
    // Reset cash so only the quantity can overflow.
    ASSERT_TRUE(portfolio.applyFill(makeFill("MSFT", Side::SELL, 1, kMax)));
    ASSERT_EQ(portfolio.getTotalCash(), 0);

    expectRejected(portfolio, makeFill("AAPL", Side::BUY, 1, 1));
}

TEST(portfolio_test, RejectsShortQuantityOverflow) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 1, kMax)));  // qty = -MAX
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, 1, 1)));     // qty = MIN, still valid
    ASSERT_EQ(portfolio.getPosition("AAPL")->quantity, kMin);

    expectRejected(portfolio, makeFill("AAPL", Side::SELL, 1, 1));
}

TEST(portfolio_test, RejectsPositionCashFlowOverflowWithoutPartialUpdate) {
    // Quantity would fit (1 -> 2) but cash_flow would not; nothing should change.
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, kMax, 1)));
    ASSERT_EQ(portfolio.getPosition("AAPL")->cash_flow, -kMax);

    expectRejected(portfolio, makeFill("AAPL", Side::BUY, 2, 1));
}

TEST(portfolio_test, RejectsPositiveCashFlowOverflow) {
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::SELL, kMax, 1)));
    ASSERT_EQ(portfolio.getTotalCash(), kMax);

    expectRejected(portfolio, makeFill("AAPL", Side::SELL, 1, 1));
}

TEST(portfolio_test, RejectsTotalCashOverflowAcrossSymbols) {
    // MSFT's own cash_flow would fit, but the portfolio total would not.
    // The rejected fill must not leave behind an MSFT entry.
    Portfolio portfolio;
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, kMax, 1)));
    ASSERT_EQ(portfolio.getTotalCash(), -kMax);

    expectRejected(portfolio, makeFill("MSFT", Side::BUY, 2, 1));
    EXPECT_EQ(portfolio.getPosition("AAPL")->cash_flow, -kMax);
}

TEST(portfolio_test, ValidFillAfterOverflowRejectionStillApplies) {
    Portfolio portfolio;
    EXPECT_FALSE(portfolio.applyFill(makeFill("AAPL", Side::BUY, kMax, 2)));
    ASSERT_TRUE(portfolio.applyFill(makeFill("AAPL", Side::BUY, 100, 10)));

    auto pos = portfolio.getPosition("AAPL");
    ASSERT_TRUE(pos.has_value());
    EXPECT_EQ(pos->quantity, 10);
    EXPECT_EQ(pos->cash_flow, -1000);
    EXPECT_EQ(portfolio.getTotalCash(), -1000);
}
