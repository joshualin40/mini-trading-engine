#include <gtest/gtest.h>
#include "../execution_engine/execution_engine.h"

namespace {
Quote makeQuote(const std::string& sym = "AAPL", int bid = 99, int ask = 101, int seq = 1) {
    return Quote{sym, bid, ask, seq};
}

Order makeOrder(OrderId id = 1, const std::string& sym = "AAPL",
                Side side = Side::BUY, Price price = 101, Quantity qty = 10) {
    return Order{id, sym, side, price, qty};
}
} // namespace

// ---------------------------------------------------------------------------
// Phase 1: quote cache
// ---------------------------------------------------------------------------

TEST(execution_engine_test, AcceptsFirstQuoteForSymbol) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 1)));
}

TEST(execution_engine_test, AcceptsNewerSequence) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 1)));
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 100, 102, 2)));
}

TEST(execution_engine_test, RejectsOlderSequence) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 5)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 50, 51, 4)));
}

TEST(execution_engine_test, RejectsDuplicateSequence) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 5)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 50, 51, 5)));
}

TEST(execution_engine_test, StaleQuoteDoesNotReplaceCachedQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 5));
    engine.addQuote(makeQuote("AAPL", 49, 50, 3)); // stale, must be ignored

    // A buy at 50 would cross the stale ask but not the live one (101).
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 50, 10)).has_value());

    auto fill = engine.execute(makeOrder(2, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->quote_sequence, 5);
    EXPECT_EQ(fill->price, 101);
}

TEST(execution_engine_test, NewerQuoteReplacesCachedQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    engine.addQuote(makeQuote("AAPL", 104, 105, 2));

    // 101 crossed the old ask but not the new one.
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 101, 10)).has_value());

    auto fill = engine.execute(makeOrder(2, "AAPL", Side::BUY, 105, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->quote_sequence, 2);
}

TEST(execution_engine_test, SequencesAreTrackedPerSymbol) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 10)));
    // Lower sequence on a different symbol is not stale.
    EXPECT_TRUE(engine.addQuote(makeQuote("MSFT", 199, 201, 1)));
}

TEST(execution_engine_test, QuotesForDifferentSymbolsAreIndependent) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    engine.addQuote(makeQuote("MSFT", 199, 201, 1));

    auto aapl = engine.execute(makeOrder(1, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(aapl.has_value());
    EXPECT_EQ(aapl->symbol, "AAPL");
    EXPECT_EQ(aapl->price, 101);

    auto msft = engine.execute(makeOrder(2, "MSFT", Side::BUY, 201, 10));
    ASSERT_TRUE(msft.has_value());
    EXPECT_EQ(msft->symbol, "MSFT");
    EXPECT_EQ(msft->price, 201);
}

// ---------------------------------------------------------------------------
// Phase 1: invalid quotes are ignored
// ---------------------------------------------------------------------------

TEST(execution_engine_test, RejectsCrossedQuote) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 102, 101, 1)));
}

TEST(execution_engine_test, InfiniteQuoteValue) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("APPL", std::numeric_limits<Price>::infinity(), 4, 1)));
    EXPECT_FALSE(engine.addQuote(makeQuote("APPL", 4, std::numeric_limits<Price>::infinity(), 1)));
}
TEST(execution_engine_test, RejectsNonPositiveBid) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 0, 101, 1)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", -1, 101, 2)));
}

TEST(execution_engine_test, RejectsNonPositiveAsk) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 0, 0, 1)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", -5, -1, 2)));
}

TEST(execution_engine_test, RejectsEmptySymbol) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("", 99, 101, 1)));
}

TEST(execution_engine_test, InvalidQuoteIsNotUsedForFills) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 102, 101, 1)); // crossed
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 200, 10)).has_value());
    EXPECT_FALSE(engine.execute(makeOrder(2, "AAPL", Side::SELL, 1, 10)).has_value());
}

TEST(execution_engine_test, InvalidQuoteDoesNotReplaceValidQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 150, 40, 2))); // crossed, newer seq

    auto fill = engine.execute(makeOrder(1, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->quote_sequence, 1);
    EXPECT_EQ(fill->price, 101);
}

TEST(execution_engine_test, InvalidQuoteDoesNotAdvanceSequence) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    engine.addQuote(makeQuote("AAPL", 150, 40, 5)); // invalid, should be ignored
    // Sequence 3 is still newer than the last *valid* quote (1).
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 100, 102, 3)));
}

// ---------------------------------------------------------------------------
// Phase 2/3: no quote
// ---------------------------------------------------------------------------

TEST(execution_engine_test, BuyWithNoQuoteDoesNotFill) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 1000, 10)).has_value());
}

TEST(execution_engine_test, SellWithNoQuoteDoesNotFill) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::SELL, 1, 10)).has_value());
}

TEST(execution_engine_test, QuoteForOtherSymbolDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("MSFT", 99, 101, 1));
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 1000, 10)).has_value());
}

// ---------------------------------------------------------------------------
// Phase 2/3: buy matching
// ---------------------------------------------------------------------------

TEST(execution_engine_test, BuyAtAskFills) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 7));

    auto fill = engine.execute(makeOrder(42, "AAPL", Side::BUY, 101, 25));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->symbol, "AAPL");
    EXPECT_EQ(fill->side, Side::BUY);
    EXPECT_EQ(fill->price, 101);
    EXPECT_EQ(fill->quantity, 25);
    EXPECT_EQ(fill->orderid, 42u);
    EXPECT_EQ(fill->quote_sequence, 7);
}

TEST(execution_engine_test, BuyAboveAskFillsAtAsk) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));

    auto fill = engine.execute(makeOrder(1, "AAPL", Side::BUY, 110, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->price, 101); // executes at the ask, not the limit
}

TEST(execution_engine_test, BuyBelowAskDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 100, 10)).has_value());
}

TEST(execution_engine_test, BuyAtBidDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 99, 10)).has_value());
}

// ---------------------------------------------------------------------------
// Phase 2/3: sell matching
// ---------------------------------------------------------------------------

TEST(execution_engine_test, SellAtBidFills) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 3));

    auto fill = engine.execute(makeOrder(7, "AAPL", Side::SELL, 99, 15));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->symbol, "AAPL");
    EXPECT_EQ(fill->side, Side::SELL);
    EXPECT_EQ(fill->price, 99);
    EXPECT_EQ(fill->quantity, 15);
    EXPECT_EQ(fill->orderid, 7u);
    EXPECT_EQ(fill->quote_sequence, 3);
}

TEST(execution_engine_test, SellBelowBidFillsAtBid) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));

    auto fill = engine.execute(makeOrder(1, "AAPL", Side::SELL, 90, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->price, 99); // executes at the bid, not the limit
}

TEST(execution_engine_test, SellAboveBidDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::SELL, 100, 10)).has_value());
}

TEST(execution_engine_test, SellAtAskDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.execute(makeOrder(1, "AAPL", Side::SELL, 101, 10)).has_value());
}

// ---------------------------------------------------------------------------
// Value semantics
// ---------------------------------------------------------------------------

TEST(execution_engine_test, FillDoesNotConsumeQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_TRUE(engine.execute(makeOrder(1, "AAPL", Side::BUY, 101, 10)).has_value());
    EXPECT_TRUE(engine.execute(makeOrder(2, "AAPL", Side::BUY, 101, 10)).has_value());
    EXPECT_TRUE(engine.execute(makeOrder(3, "AAPL", Side::SELL, 99, 10)).has_value());
}

TEST(execution_engine_test, CachedQuoteIsACopy) {
    ExecutionEngine engine;
    Quote q = makeQuote("AAPL", 99, 101, 1);
    engine.addQuote(q);
    q.ask = 1000; // mutating the caller's quote must not affect the engine

    auto fill = engine.execute(makeOrder(1, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->price, 101);
}

