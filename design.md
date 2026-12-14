# Market Data Aggregation Service — Design

## Scope

The service receives price updates from independent simulated sources. For each instrument, it keeps the latest valid quote from each source and reports the highest bid and lowest offer. Those two prices can come from different sources. Everything runs in one C++17 program; there is no live data feed.

## Architecture and data flow

```mermaid
flowchart LR
    A["Source A"] -->|QuoteUpdate| Core["MarketDataAggregator"]
    B["Source B"] -->|QuoteUpdate| Core
    Core -->|Snapshot copy| View["Consumer / console demo"]
```

- **Sources** submit fixed batches of synthetic quotes. They do not choose the best prices or manage shared data.
- **`MarketDataAggregator`** validates updates, owns the latest quotes and recalculates the result for the affected instrument.
- **Consumers** can request one instrument with `getAggregatedQuote()` or a snapshot of all instruments with `getAggregatedQuotes()`. An instrument with no accepted update has no result. The demo prints the final snapshot after both sources finish.

The sources call `processUpdate()` directly. A message queue, a separate aggregation worker and push notifications were considered, but they would add buffering, shutdown and delivery rules without helping this small exercise. The public methods define the input and output boundaries without requiring a class hierarchy or network adapter.

## Data model

| Type | What it represents |
|---|---|
| `Quote` | A bid, an offer and a timestamp. Each input carries both prices, so there is no bid/offer type flag. |
| `QuoteUpdate` | An incoming message: source ID, instrument ID and `Quote`. The IDs tell the aggregator where to store the quote. |
| `AggregatedQuote` | A result for one instrument: the best bid and best offer, each with its own source ID and timestamp. The result can be used on its own. |

These are simple value types. `SourceId` and `InstrumentId` are named `std::string` aliases: they make the code easier to read, but the compiler does not prevent swapping them. Separate wrapper types would provide that protection at the cost of more code for comparisons and map keys. Prices use `double` because the simulation only compares synthetic prices and has no prescribed decimal precision. A system with defined tick sizes could use integer ticks or fixed-point prices instead.

The aggregator owns **two maps**:

| Member | Keys and value | Purpose |
|---|---|---|
| `m_latestQuotes` | Instrument → source → `Quote` | The source of truth. Each instrument has its own inner map. |
| `m_aggQuotes` | Instrument → `AggregatedQuote` | The calculated result, kept so a reader does not have to scan the sources again. |

For example, an update from A for GBPUSD supplies both keys: `m_latestQuotes["GBPUSD"]["A"]`. Only the `Quote` is stored there; the source and instrument are already represented by the keys. An update from A for EURUSD goes in a different inner map. A newer accepted update for the same pair replaces the old entry rather than adding to a history. The maps grow with the number of distinct instrument/source pairs, not with the number of messages.

## How an update is processed

1. Reject empty IDs, non-finite or non-positive prices, and quotes where the bid exceeds the offer. A bid equal to the offer is allowed within a single source quote.
2. Acquire the aggregator's mutex. If the source already has a quote for this instrument, accept the update only if its timestamp is strictly newer. Timestamps are compared only within the same instrument/source pair. An older update, an equal timestamp or a newer invalid update leaves the last valid quote in place.
3. Insert or replace the source's quote. Scan **all current source quotes for that instrument**, choosing the highest bid and lowest offer independently. Store the result before releasing the lock. `processUpdate()` returns whether the update was accepted, not whether the best prices changed.

Scanning matters when a winner gets worse. If A bids `101.00` and B bids `100.80`, A wins. If A's next bid is `100.50`, B now wins. Comparing only the new bid with the old published price would incorrectly leave `101.00` in place. A scan costs O(S) per accepted update, where S is the number of sources for the affected instrument; other instruments are not scanned. Keeping only the last aggregate would lose the other candidates. Maintaining sorted price indexes would avoid the full scan but add bookkeeping on every replacement. Calculating only when a consumer asks would avoid the second map but repeat the scan on reads.

- **Ties:** Use strict `>` for bids and `<` for offers. The first tied quote encountered in the scan stays selected. The map's iteration order is unspecified, so consumers can rely on the price, not which tied source or timestamp is reported. There is no rule that favours the previous winner or the latest arrival.
- **Crossed result:** Valid quotes from different sources can produce a best bid above the best offer. The service reports both prices as calculated; `isCrossed()` lets a consumer identify that case. Equal best prices are not crossed.

## Concurrent access and shutdown

One mutex protects both maps. Validation of the incoming fields needs no lock because it does not read shared state. The stored-timestamp check, replacement and recalculation run under the same lock so another writer cannot slip in between the check and the write. The calculation helper does not acquire the lock again.

The read methods use that same mutex and return copies. A reader gets the state before or after a completed update, not halfway through it. Copying the result under the lock lets the caller use it safely after the lock is released. Locking the whole aggregator also means that unrelated instruments and readers can block one another; for two short simulated batches, that is simpler than coordinating per-instrument locks and whole-map snapshots.

Copying all aggregates takes O(I) time while holding the mutex, where I is the number of instruments.

The demo starts both source tasks before waiting on either, and waits for them to finish before the aggregator goes out of scope. The batches end on their own, so there is no stop flag or queue to drain. The futures also let `main()` report errors thrown by a worker. Lock guards release the mutex on normal returns and exceptions, but they do **not** roll back state if an exceptional failure occurs between the two map writes. The two-map update does not promise transactional recovery in that case.

## Verification and limits

The seven CTest cases cover winners from different sources, replacement of a winner, instrument isolation, invalid updates, older or equal timestamps, tied prices, and concurrent readers and writers. Fixed inputs make the expected outcomes easy to check. The concurrent test checks behaviour when operations overlap; it is not proof that every possible thread schedule is safe. See [README.md](README.md) for build and test commands.

Quotes do not expire automatically and no history is kept. The simulator uses a fixed set of IDs; a real feed would need rules for removing inactive instruments or disconnected sources. If measurements show contention, per-instrument locking or less expensive snapshots could be considered. If sources and consumers need to run at different rates, a bounded queue and a clear rule for what happens when it fills would be a separate design decision. None of those extensions is needed for the demo.
