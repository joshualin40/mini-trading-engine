Portfolio & Positions Module: 05-portfolio

Objective: Track executed quantities and cash impact by symbol.

Relevant concepts: unordered_map, references, const, ownership and numeric correctness.

Implementation phases 

Phase 1 — Position 
Define Position with signed quantity and accumulated cash flow.
Phase 2 — Bookkeeping 
Apply each Fill; Buy increases quantity and decreases cash; Sell does the reverse.
Phase 3 — Queries 
Return position(symbol) and total cash. Handle missing symbols.
Phase 4 — Tests 
Test multiple symbols, buy then sell, empty portfolio, and invalid fill values.