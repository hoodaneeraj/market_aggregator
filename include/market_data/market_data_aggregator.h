#pragma once
#include <optional>
#include "quote.h"
#include <mutex>

namespace market_data {

class MarketDataAggregator {

    private:
        mutable std::mutex mutex_;
        LatestQuotes m_latestQuotes;
        AggregatedQuotes m_aggQuotes;
        static AggregatedQuote calculateAggregate(const InstrumentId &id, 
            const std::unordered_map<SourceId, Quote> &sourceQuote); 

    public:
        MarketDataAggregator() = default;
        bool processUpdate(const QuoteUpdate & update);
        std::optional<AggregatedQuote> getAggregatedQuote(const InstrumentId & id) const;
        [[nodiscard]]
        AggregatedQuotes getAggregatedQuotes() const; 

};

} // namespace market_data
