#pragma once

#include <chrono>
#include <string>
#include <unordered_map>

namespace market_data {

using SourceId = std::string;
using InstrumentId = std::string;
using Timestamp = std::chrono::system_clock::time_point;

struct Quote {
    double bidPrice{};
    double offerPrice{};
    Timestamp timestamp{};
};

struct QuoteUpdate {
    SourceId sourceId;
    InstrumentId instrumentId;
    Quote quote;
};

struct AggregatedQuote {
    InstrumentId instrumentId;

    double bestBidPrice{};
    SourceId bestBidSource;
    Timestamp bestBidTimestamp{};

    double bestOfferPrice{};
    SourceId bestOfferSource;
    Timestamp bestOfferTimestamp{};

    [[nodiscard]]
    bool isCrossed() const noexcept
    {
        return bestBidPrice > bestOfferPrice;
    }
};

using LatestQuotes =
    std::unordered_map<
        InstrumentId,
        std::unordered_map<SourceId, Quote>>;

using AggregatedQuotes =
    std::unordered_map<
        InstrumentId,
        AggregatedQuote>;

} // namespace market_data