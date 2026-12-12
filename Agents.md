# Market Data Aggregator

## Project purpose

This repository implements a small C++17 market-data aggregation application.

The application receives synthetic market-data updates from multiple independent sources. Each update identifies a source and instrument and contains a two-sided quote consisting of bid price, offer price and timestamp.

The application will:

- Validate incoming updates.
- Retain the latest valid quote for each instrument/source combination.
- Calculate the highest valid bid and lowest valid offer for each instrument.
- Provide aggregated quotes to downstream consumers.
- Support concurrent update processing.
- Shut down all worker threads cleanly.
- Include automated tests for core behaviour and relevant edge cases.

## Scope boundaries

- Use synthetic market data only.
- External network connectivity is not required.
- Databases are not required.
- Graphical interfaces are not required.
- Production deployment infrastructure is not required.
- Do not introduce unnecessary frameworks or external dependencies.

## Technical constraints

- Use standard C++17.
- Keep the implementation portable across MSVC, GCC and Clang.
- Prefer standard-library facilities.
- Use CMake for building and CTest for automated tests.
- Avoid compiler-specific and operating-system-specific code unless explicitly required.
- Prefer clear, proportionate solutions over unnecessary abstraction.

## Current domain model

The agreed domain vocabulary is:

- `SourceId`: alias for `std::string`.
- `InstrumentId`: alias for `std::string`.
- `Timestamp`: alias for `std::chrono::system_clock::time_point`.
- `Quote`: contains bid price, offer price and timestamp.
- `QuoteUpdate`: transient input containing source ID, instrument ID and `Quote`.
- `AggregatedQuote`: calculated best bid and best offer for one instrument.
- `LatestQuotes`: nested canonical state with the structure `InstrumentId → SourceId → Quote`.
- `AggregatedQuotes`: derived state with the structure `InstrumentId → AggregatedQuote`.

The aggregator will contain two top-level state maps:

- `latestQuotes_`
- `aggregatedQuotes_`

Do not rename or redesign these agreed types unless the current task explicitly requests it.

## Working conventions

- Inspect the existing repository before editing.
- Follow the existing namespace, file layout and naming conventions.
- Reuse existing files and types where appropriate.
- Do not overwrite or modify unrelated code.
- Keep each change limited to the requested increment.
- Do not add placeholder abstractions for functionality that has not yet been requested.
- Build the complete project after code changes.
- Run the relevant automated tests.
- Report the files changed and the build and test results.