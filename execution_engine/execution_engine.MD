Execution Engine
Module: 04-execution-engine
Objective: Fill marketable limit orders using the latest simulated top-of-book quote.
Relevant concepts: unordered_map, optional, value semantics, basic order execution.

Implementation phases

Phase 1 — Quote cache
Store last valid Quote per symbol in unordered_map. Ignore older sequence numbers.

Phase 2 — Matching rule
For Buy, execute at ask if limit >= ask; for Sell, at bid if limit <= bid.

Phase 3 — Result
Return std::optional<Fill>; no fill if no quote or limit does not cross.

Phase 4 — Tests
Test buy/sell, no quote, stale quote, crossing limits, and invalid quotes.