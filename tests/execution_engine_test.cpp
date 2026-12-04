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

TEST(ExecutionEngineTest, AcceptsFirstQuoteForSymbol) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 1)));
}

TEST(ExecutionEngineTest, AcceptsNewerSequence) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 1)));
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 100, 102, 2)));
}

TEST(ExecutionEngineTest, RejectsOlderSequence) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 5)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 50, 51, 4)));
}

TEST(ExecutionEngineTest, RejectsDuplicateSequence) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 5)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 50, 51, 5)));
}

TEST(ExecutionEngineTest, StaleQuoteDoesNotReplaceCachedQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 5));
    engine.addQuote(makeQuote("AAPL", 49, 50, 3)); // stale, must be ignored

    // A buy at 50 would cross the stale ask but not the live one (101).
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 50, 10)).has_value());

    auto fill = engine.fill(makeOrder(2, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->quote_sequence, 5);
    EXPECT_EQ(fill->price, 101);
}

TEST(ExecutionEngineTest, NewerQuoteReplacesCachedQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    engine.addQuote(makeQuote("AAPL", 104, 105, 2));

    // 101 crossed the old ask but not the new one.
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 101, 10)).has_value());

    auto fill = engine.fill(makeOrder(2, "AAPL", Side::BUY, 105, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->quote_sequence, 2);
}

TEST(ExecutionEngineTest, SequencesAreTrackedPerSymbol) {
    ExecutionEngine engine;
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 99, 101, 10)));
    // Lower sequence on a different symbol is not stale.
    EXPECT_TRUE(engine.addQuote(makeQuote("MSFT", 199, 201, 1)));
}

TEST(ExecutionEngineTest, QuotesForDifferentSymbolsAreIndependent) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    engine.addQuote(makeQuote("MSFT", 199, 201, 1));

    auto aapl = engine.fill(makeOrder(1, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(aapl.has_value());
    EXPECT_EQ(aapl->symbol, "AAPL");
    EXPECT_EQ(aapl->price, 101);

    auto msft = engine.fill(makeOrder(2, "MSFT", Side::BUY, 201, 10));
    ASSERT_TRUE(msft.has_value());
    EXPECT_EQ(msft->symbol, "MSFT");
    EXPECT_EQ(msft->price, 201);
}

// ---------------------------------------------------------------------------
// Phase 1: invalid quotes are ignored
// ---------------------------------------------------------------------------

TEST(ExecutionEngineTest, RejectsCrossedQuote) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 102, 101, 1)));
}

TEST(ExecutionEngineTest, RejectsNonPositiveBid) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 0, 101, 1)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", -1, 101, 2)));
}

TEST(ExecutionEngineTest, RejectsNonPositiveAsk) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 0, 0, 1)));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", -5, -1, 2)));
}

TEST(ExecutionEngineTest, RejectsEmptySymbol) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.addQuote(makeQuote("", 99, 101, 1)));
}

TEST(ExecutionEngineTest, InvalidQuoteIsNotUsedForFills) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 102, 101, 1)); // crossed
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 200, 10)).has_value());
    EXPECT_FALSE(engine.fill(makeOrder(2, "AAPL", Side::SELL, 1, 10)).has_value());
}

TEST(ExecutionEngineTest, InvalidQuoteDoesNotReplaceValidQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.addQuote(makeQuote("AAPL", 150, 40, 2))); // crossed, newer seq

    auto fill = engine.fill(makeOrder(1, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->quote_sequence, 1);
    EXPECT_EQ(fill->price, 101);
}

TEST(ExecutionEngineTest, InvalidQuoteDoesNotAdvanceSequence) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    engine.addQuote(makeQuote("AAPL", 150, 40, 5)); // invalid, should be ignored
    // Sequence 3 is still newer than the last *valid* quote (1).
    EXPECT_TRUE(engine.addQuote(makeQuote("AAPL", 100, 102, 3)));
}

// ---------------------------------------------------------------------------
// Phase 2/3: no quote
// ---------------------------------------------------------------------------

TEST(ExecutionEngineTest, BuyWithNoQuoteDoesNotFill) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 1000, 10)).has_value());
}

TEST(ExecutionEngineTest, SellWithNoQuoteDoesNotFill) {
    ExecutionEngine engine;
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::SELL, 1, 10)).has_value());
}

TEST(ExecutionEngineTest, QuoteForOtherSymbolDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("MSFT", 99, 101, 1));
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 1000, 10)).has_value());
}

// ---------------------------------------------------------------------------
// Phase 2/3: buy matching
// ---------------------------------------------------------------------------

TEST(ExecutionEngineTest, BuyAtAskFills) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 7));

    auto fill = engine.fill(makeOrder(42, "AAPL", Side::BUY, 101, 25));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->symbol, "AAPL");
    EXPECT_EQ(fill->side, Side::BUY);
    EXPECT_EQ(fill->price, 101);
    EXPECT_EQ(fill->quantity, 25);
    EXPECT_EQ(fill->orderid, 42u);
    EXPECT_EQ(fill->quote_sequence, 7);
}

TEST(ExecutionEngineTest, BuyAboveAskFillsAtAsk) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));

    auto fill = engine.fill(makeOrder(1, "AAPL", Side::BUY, 110, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->price, 101); // executes at the ask, not the limit
}

TEST(ExecutionEngineTest, BuyBelowAskDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 100, 10)).has_value());
}

TEST(ExecutionEngineTest, BuyAtBidDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 99, 10)).has_value());
}

// ---------------------------------------------------------------------------
// Phase 2/3: sell matching
// ---------------------------------------------------------------------------

TEST(ExecutionEngineTest, SellAtBidFills) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 3));

    auto fill = engine.fill(makeOrder(7, "AAPL", Side::SELL, 99, 15));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->symbol, "AAPL");
    EXPECT_EQ(fill->side, Side::SELL);
    EXPECT_EQ(fill->price, 99);
    EXPECT_EQ(fill->quantity, 15);
    EXPECT_EQ(fill->orderid, 7u);
    EXPECT_EQ(fill->quote_sequence, 3);
}

TEST(ExecutionEngineTest, SellBelowBidFillsAtBid) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));

    auto fill = engine.fill(makeOrder(1, "AAPL", Side::SELL, 90, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->price, 99); // executes at the bid, not the limit
}

TEST(ExecutionEngineTest, SellAboveBidDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::SELL, 100, 10)).has_value());
}

TEST(ExecutionEngineTest, SellAtAskDoesNotFill) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_FALSE(engine.fill(makeOrder(1, "AAPL", Side::SELL, 101, 10)).has_value());
}

// ---------------------------------------------------------------------------
// Value semantics
// ---------------------------------------------------------------------------

TEST(ExecutionEngineTest, FillDoesNotConsumeQuote) {
    ExecutionEngine engine;
    engine.addQuote(makeQuote("AAPL", 99, 101, 1));
    EXPECT_TRUE(engine.fill(makeOrder(1, "AAPL", Side::BUY, 101, 10)).has_value());
    EXPECT_TRUE(engine.fill(makeOrder(2, "AAPL", Side::BUY, 101, 10)).has_value());
    EXPECT_TRUE(engine.fill(makeOrder(3, "AAPL", Side::SELL, 99, 10)).has_value());
}

TEST(ExecutionEngineTest, CachedQuoteIsACopy) {
    ExecutionEngine engine;
    Quote q = makeQuote("AAPL", 99, 101, 1);
    engine.addQuote(q);
    q.ask = 1000; // mutating the caller's quote must not affect the engine

    auto fill = engine.fill(makeOrder(1, "AAPL", Side::BUY, 101, 10));
    ASSERT_TRUE(fill.has_value());
    EXPECT_EQ(fill->price, 101);
}
