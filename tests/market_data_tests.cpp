#include "market_data/market_data_aggregator.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <future>
#include <iostream>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace market_data;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error{message};
    }
}

Timestamp at(int milliseconds) {
    return Timestamp{} + std::chrono::milliseconds{milliseconds};
}

AggregatedQuote quoteFor(const MarketDataAggregator& aggregator, const InstrumentId& id) {
    const auto result = aggregator.getAggregatedQuote(id);
    require(result.has_value(), "Expected instrument is missing");
    return *result;
}

void requireQuote(const AggregatedQuote& actual, const AggregatedQuote& expected) {
    require(actual.instrumentId == expected.instrumentId, "Wrong instrument");
    require(actual.bestBidPrice == expected.bestBidPrice, "Wrong bid price");
    require(actual.bestBidSource == expected.bestBidSource, "Wrong bid source");
    require(actual.bestBidTimestamp == expected.bestBidTimestamp, "Wrong bid timestamp");
    require(actual.bestOfferPrice == expected.bestOfferPrice, "Wrong offer price");
    require(actual.bestOfferSource == expected.bestOfferSource, "Wrong offer source");
    require(actual.bestOfferTimestamp == expected.bestOfferTimestamp, "Wrong offer timestamp");
}

void independent_winners() {
    MarketDataAggregator aggregator;
    require(aggregator.processUpdate({"A", "GBPUSD", {100.0, 110.0, at(10)}}), "A rejected");
    require(aggregator.processUpdate({"B", "GBPUSD", {105.0, 115.0, at(20)}}), "B rejected");
    const AggregatedQuote expected{"GBPUSD", 105.0, "B", at(20), 110.0, "A", at(10)};
    requireQuote(quoteFor(aggregator, "GBPUSD"), expected);
    const auto snapshot = aggregator.getAggregatedQuotes();
    require(snapshot.size() == 1, "Expected one instrument");
    requireQuote(snapshot.at("GBPUSD"), expected);
}

void winner_replacement() {
    MarketDataAggregator bids;
    require(bids.processUpdate({"A", "GBPUSD", {105.0, 120.0, at(10)}}), "A rejected");
    require(bids.processUpdate({"B", "GBPUSD", {100.0, 115.0, at(20)}}), "B rejected");
    require(quoteFor(bids, "GBPUSD").bestBidSource == "A", "A should initially win bid");
    require(bids.processUpdate({"A", "GBPUSD", {99.0, 120.0, at(30)}}), "Lower bid rejected");
    requireQuote(quoteFor(bids, "GBPUSD"),
                 {"GBPUSD", 100.0, "B", at(20), 115.0, "B", at(20)});

    MarketDataAggregator offers;
    require(offers.processUpdate({"A", "GBPUSD", {90.0, 105.0, at(10)}}), "A rejected");
    require(offers.processUpdate({"B", "GBPUSD", {95.0, 110.0, at(20)}}), "B rejected");
    require(quoteFor(offers, "GBPUSD").bestOfferSource == "A", "A should initially win offer");
    require(offers.processUpdate({"A", "GBPUSD", {90.0, 120.0, at(30)}}), "Higher offer rejected");
    requireQuote(quoteFor(offers, "GBPUSD"),
                 {"GBPUSD", 95.0, "B", at(20), 110.0, "B", at(20)});
}

void instrument_isolation() {
    MarketDataAggregator aggregator;
    require(aggregator.getAggregatedQuotes().empty(), "Initial snapshot should be empty");
    require(!aggregator.getAggregatedQuote("UNKNOWN"), "Unknown instrument should be absent");
    require(aggregator.processUpdate({"A", "EURUSD", {200.0, 210.0, at(20)}}), "EURUSD rejected");
    require(aggregator.processUpdate({"A", "GBPUSD", {100.0, 110.0, at(10)}}), "GBPUSD rejected");
    const auto euroBefore = quoteFor(aggregator, "EURUSD");
    require(aggregator.processUpdate({"A", "GBPUSD", {101.0, 109.0, at(30)}}), "GBPUSD update rejected");
    requireQuote(quoteFor(aggregator, "EURUSD"), euroBefore);
    const auto snapshot = aggregator.getAggregatedQuotes();
    require(snapshot.size() == 2, "Expected exactly two instruments");
    requireQuote(snapshot.at("EURUSD"), euroBefore);
    requireQuote(snapshot.at("GBPUSD"), {"GBPUSD", 101.0, "A", at(30), 109.0, "A", at(30)});
    require(!aggregator.getAggregatedQuote("UNKNOWN"), "Unknown instrument should remain absent");
    require(aggregator.getAggregatedQuotes().size() == 2, "Lookup must not insert an instrument");
}

void invalid_updates() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<QuoteUpdate> invalid{
        {"", "GBPUSD", {100.0, 110.0, at(30)}},
        {"A", "", {100.0, 110.0, at(30)}}
    };
    const std::array<std::pair<double, double>, 11> prices{{
        {0.0, 110.0}, {-1.0, 110.0}, {100.0, 0.0}, {100.0, -1.0},
        {nan, 110.0}, {inf, 110.0}, {-inf, 110.0},
        {100.0, nan}, {100.0, inf}, {100.0, -inf}, {111.0, 110.0}
    }};
    for (const auto& price : prices) {
        invalid.push_back({"A", "GBPUSD", {price.first, price.second, at(30)}});
    }
    for (std::size_t i = 0; i < invalid.size(); ++i) {
        MarketDataAggregator aggregator;
        require(aggregator.processUpdate({"A", "GBPUSD", {100.0, 110.0, at(10)}}), "Valid quote rejected");
        if (aggregator.processUpdate(invalid[i])) {
            throw std::runtime_error{"Accepted invalid case " + std::to_string(i)};
        }
        const AggregatedQuote expected{"GBPUSD", 100.0, "A", at(10), 110.0, "A", at(10)};
        requireQuote(quoteFor(aggregator, "GBPUSD"), expected);
        const auto snapshot = aggregator.getAggregatedQuotes();
        require(snapshot.size() == 1, "Invalid update changed instrument count");
        requireQuote(snapshot.at("GBPUSD"), expected);
        // Rejection must not advance the stored timestamp to the invalid update's time.
        require(aggregator.processUpdate({"A", "GBPUSD", {101.0, 111.0, at(20)}}),
                "Invalid update advanced the stored timestamp");
        requireQuote(quoteFor(aggregator, "GBPUSD"),
                     {"GBPUSD", 101.0, "A", at(20), 111.0, "A", at(20)});
    }
}

void stale_updates() {
    MarketDataAggregator aggregator;
    require(aggregator.processUpdate({"A", "GBPUSD", {100.0, 110.0, at(20)}}), "A rejected");
    require(aggregator.processUpdate({"B", "GBPUSD", {105.0, 115.0, at(10)}}), "Independent source rejected");
    const AggregatedQuote expected{"GBPUSD", 105.0, "B", at(10), 110.0, "A", at(20)};
    for (const int timestamp : {19, 20}) {
        require(!aggregator.processUpdate({"A", "GBPUSD", {106.0, 109.0, at(timestamp)}}),
                "Older or equal timestamp accepted");
        requireQuote(quoteFor(aggregator, "GBPUSD"), expected);
        requireQuote(aggregator.getAggregatedQuotes().at("GBPUSD"), expected);
    }
    // A later recalculation must still use A's last accepted quote.
    require(aggregator.processUpdate({"B", "GBPUSD", {104.0, 116.0, at(30)}}), "Newer quote rejected");
    requireQuote(quoteFor(aggregator, "GBPUSD"),
                 {"GBPUSD", 104.0, "B", at(30), 110.0, "A", at(20)});
}

void tied_prices() {
    MarketDataAggregator aggregator;
    require(aggregator.processUpdate({"A", "GBPUSD", {100.0, 110.0, at(10)}}), "A rejected");
    require(aggregator.processUpdate({"B", "GBPUSD", {100.0, 110.0, at(20)}}), "B rejected");
    const auto quote = quoteFor(aggregator, "GBPUSD");
    require(quote.bestBidPrice == 100.0 && quote.bestOfferPrice == 110.0, "Wrong tied prices");
    const auto snapshot = aggregator.getAggregatedQuotes();
    require(snapshot.at("GBPUSD").bestBidPrice == 100.0 &&
            snapshot.at("GBPUSD").bestOfferPrice == 110.0, "Wrong tied snapshot prices");
}

void concurrent_updates() {
    MarketDataAggregator aggregator;
    std::array<std::vector<QuoteUpdate>, 2> batches;
    for (int i = 0; i < 64; ++i) {
        const char* instrument = i % 2 == 0 ? "GBPUSD" : "EURUSD";
        batches[0].push_back({"A", instrument, {1000.0 + i, 4000.0 + i, at(1000 + i)}});
        batches[1].push_back({"B", instrument, {500.0 + i, 3000.0 - i, at(2000 + i)}});
    }

    std::promise<void> startPromise;
    const auto start = startPromise.get_future().share();
    std::array<std::atomic<std::size_t>, 2> submitted{{0, 0}};
    std::atomic<int> writersRemaining{2};
    std::atomic<bool> cancelled{false};
    std::mutex checkpointMutex;
    std::condition_variable checkpoint;
    int writersAtCheckpoint = 0;
    bool readerChecked = false;
    std::size_t snapshotsChecked = 0;

    const auto cancel = [&] {
        {
            std::lock_guard<std::mutex> lock(checkpointMutex);
            cancelled.store(true);
        }
        checkpoint.notify_all();
    };

    const auto checkSnapshot = [&] {
        const auto snapshot = aggregator.getAggregatedQuotes();
        require(!snapshot.empty(), "Expected a non-empty concurrent snapshot");
        for (const auto& entry : snapshot) {
            const auto& quote = entry.second;
            require(quote.instrumentId == entry.first, "Snapshot key does not match instrument");
            bool bidMatches = false;
            bool offerMatches = false;
            for (std::size_t writer = 0; writer < batches.size(); ++writer) {
                const auto count = submitted[writer].load();
                for (std::size_t i = 0; i < count; ++i) {
                    const auto& update = batches[writer][i];
                    if (update.instrumentId != entry.first) continue;
                    bidMatches = bidMatches || (quote.bestBidSource == update.sourceId &&
                        quote.bestBidPrice == update.quote.bidPrice &&
                        quote.bestBidTimestamp == update.quote.timestamp);
                    offerMatches = offerMatches || (quote.bestOfferSource == update.sourceId &&
                        quote.bestOfferPrice == update.quote.offerPrice &&
                        quote.bestOfferTimestamp == update.quote.timestamp);
                }
            }
            require(bidMatches, "Snapshot bid does not match a submitted quote");
            require(offerMatches, "Snapshot offer does not match a submitted quote");
        }
        ++snapshotsChecked;
    };

    const auto writer = [&](std::size_t index) {
        start.wait();
        try {
            for (std::size_t i = 0; i < batches[index].size() && !cancelled.load(); ++i) {
                submitted[index].store(i + 1);
                require(aggregator.processUpdate(batches[index][i]), "Concurrent update rejected");
                if (i == 0) {
                    std::unique_lock<std::mutex> lock(checkpointMutex);
                    ++writersAtCheckpoint;
                    checkpoint.notify_all();
                    checkpoint.wait(lock, [&] { return readerChecked || cancelled.load(); });
                }
            }
        } catch (...) {
            cancel();
            --writersRemaining;
            throw;
        }
        --writersRemaining;
    };

    const auto reader = [&] {
        start.wait();
        try {
            {
                std::unique_lock<std::mutex> lock(checkpointMutex);
                checkpoint.wait(lock, [&] { return writersAtCheckpoint == 2 || cancelled.load(); });
            }
            if (cancelled.load()) return;
            // Both writers remain active until this first non-empty snapshot is checked.
            checkSnapshot();
            {
                std::lock_guard<std::mutex> lock(checkpointMutex);
                readerChecked = true;
            }
            checkpoint.notify_all();
            while (writersRemaining.load() != 0 && !cancelled.load()) {
                checkSnapshot();
            }
        } catch (...) {
            cancel();
            throw;
        }
    };

    std::array<std::future<void>, 3> workers;
    try {
        workers[0] = std::async(std::launch::async, writer, 0);
        workers[1] = std::async(std::launch::async, writer, 1);
        workers[2] = std::async(std::launch::async, reader);
    } catch (...) {
        cancel();
        startPromise.set_value();
        for (auto& worker : workers) {
            if (worker.valid()) worker.wait();
        }
        throw;
    }
    startPromise.set_value();
    std::exception_ptr failure;
    for (auto& worker : workers) {
        try {
            worker.get();
        } catch (...) {
            if (!failure) failure = std::current_exception();
        }
    }
    if (failure) std::rethrow_exception(failure);
    require(snapshotsChecked > 0, "Reader did not check any snapshots");
    const auto final = aggregator.getAggregatedQuotes();
    require(final.size() == 2, "Wrong final instrument count");
    const AggregatedQuote gbp{"GBPUSD", 1062.0, "A", at(1062), 2938.0, "B", at(2062)};
    const AggregatedQuote eur{"EURUSD", 1063.0, "A", at(1063), 2937.0, "B", at(2063)};
    requireQuote(final.at("GBPUSD"), gbp);
    requireQuote(final.at("EURUSD"), eur);
    requireQuote(quoteFor(aggregator, "GBPUSD"), gbp);
    requireQuote(quoteFor(aggregator, "EURUSD"), eur);
}

} // namespace

int main(int argc, char* argv[]) {
    const std::pair<const char*, void (*)()> tests[]{
        {"independent_winners", independent_winners},
        {"winner_replacement", winner_replacement},
        {"instrument_isolation", instrument_isolation},
        {"invalid_updates", invalid_updates},
        {"stale_updates", stale_updates},
        {"tied_prices", tied_prices},
        {"concurrent_updates", concurrent_updates}
    };
    int failures = 0;
    bool matched = false;
    for (const auto& test : tests) {
        if (argc > 1 && std::string{argv[1]} != test.first) continue;
        matched = true;
        try {
            test.second();
            std::cout << "PASS: " << test.first << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL: " << test.first << ": " << error.what() << '\n';
        } catch (...) {
            ++failures;
            std::cerr << "FAIL: " << test.first << ": unknown exception\n";
        }
    }
    if (!matched) std::cerr << "Unknown test case\n";
    return failures == 0 && matched ? 0 : 1;
}
