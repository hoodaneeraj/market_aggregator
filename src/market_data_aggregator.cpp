#include "market_data/market_data_aggregator.h"

namespace market_data {

AggregatedQuotes MarketDataAggregator::getAggregatedQuotes() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return m_aggQuotes;
}
std::optional<AggregatedQuote>
MarketDataAggregator::getAggregatedQuote(const InstrumentId &id) const
{
    std::lock_guard<std::mutex> lock(mutex_);

    auto itr = m_aggQuotes.find(id);
    if(itr==m_aggQuotes.end())
    {
        return std::nullopt;
    }
    return itr->second;
}
//CalculateAggregate , looks at the existing aggregates and 
//returns a new aggregate quote for the instrument , 
//the sourceQuote is already updated with latest quote before being passed to calculateAggregate
  
AggregatedQuote MarketDataAggregator::calculateAggregate(
    const InstrumentId& id,
    const std::unordered_map<SourceId, Quote>& sourceQuotes)
{
    if (sourceQuotes.empty()) {
        throw std::logic_error{"Empty source map"};
    }

    auto bestBid = sourceQuotes.begin();
    auto bestOffer = sourceQuotes.begin();

    for (auto itr = sourceQuotes.begin(); itr != sourceQuotes.end(); ++itr) {
    const Quote& quote = itr->second;

    if (quote.bidPrice > bestBid->second.bidPrice) {
        bestBid = itr;
    }

    if (quote.offerPrice < bestOffer->second.offerPrice) {
        bestOffer = itr;
    }
    }

    return AggregatedQuote{
        id,
        bestBid->second.bidPrice, bestBid->first, bestBid->second.timestamp,
        bestOffer->second.offerPrice, bestOffer->first, bestOffer->second.timestamp
    };
}
//Helper function to validate the incoming QuoteUpdate
bool isValidQuoteUpdate(const QuoteUpdate& update) noexcept
{
    const Quote& quote = update.quote;

    return !update.sourceId.empty() &&
           !update.instrumentId.empty() &&
           std::isfinite(quote.bidPrice) &&
           std::isfinite(quote.offerPrice) &&
           quote.bidPrice > 0.0 &&
           quote.offerPrice > 0.0 &&
           quote.bidPrice <= quote.offerPrice;
}

bool MarketDataAggregator::processUpdate(const QuoteUpdate & update)
{
    //Validate the incoming QuoteUpdate
    if(!isValidQuoteUpdate(update))
        return false;
    std::lock_guard<std::mutex> lock(mutex_);

    //get existing quotes from all sources this id
    auto& sourceQuotes = m_latestQuotes[update.instrumentId];
    const auto existingQuote = sourceQuotes.find(update.sourceId);

    //Check if the existing timestamp is not newer
    if (existingQuote != sourceQuotes.end() &&
        update.quote.timestamp <= existingQuote->second.timestamp) {
        return false;
    }

    //Insert or update the quote to a sourceId
    sourceQuotes.insert_or_assign(update.sourceId, update.quote);

    //recalculate the instrument
    m_aggQuotes.insert_or_assign( update.instrumentId,
        calculateAggregate( update.instrumentId, 
            sourceQuotes));
    

    return true;

}

} // namespace market_data
