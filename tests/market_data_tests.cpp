#include "market_data/market_data_aggregator.h"

int main() {
    try {
        [[maybe_unused]] market_data::MarketDataAggregator aggregator;
        return 0;
    } catch (...) {
        return 1;
    }
}
