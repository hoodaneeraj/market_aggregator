#include "market_data/market_data_aggregator.h"

#include <array>
#include <chrono>
#include <exception>
#include <future>
#include <iomanip>
#include <iostream>
#include <stdexcept>

int main()
{
    using market_data::MarketDataAggregator;
    using market_data::QuoteUpdate;

    try {
        MarketDataAggregator aggregator;

        const auto t1 = std::chrono::system_clock::now();
        const auto t2 = t1 + std::chrono::milliseconds{1};

        const std::array<QuoteUpdate, 3> sourceA{{
            {"A", "GBPUSD", {1.2501, 1.2506, t1}},
            {"A", "EURUSD", {1.0800, 1.0803, t1}},
            {"A", "GBPUSD", {1.2500, 1.2505, t2}},
        }};

        const std::array<QuoteUpdate, 2> sourceB{{
            {"B", "GBPUSD", {1.2499, 1.2503, t1}},
            {"B", "EURUSD", {1.0801, 1.0804, t1}},
        }};

        const auto submit = [&aggregator](const auto& updates) {
            for (const auto& update : updates) {
                if (!aggregator.processUpdate(update)) {
                    throw std::runtime_error{
                        "Unexpected rejected update from source " +
                        update.sourceId + " for " + update.instrumentId
                    };
                }
            }
        };

        auto workerA = std::async(std::launch::async, [&] {
            submit(sourceA);
        });

        auto workerB = std::async(std::launch::async, [&] {
            submit(sourceB);
        });

        workerA.get();
        workerB.get();

        const auto snapshot = aggregator.getAggregatedQuotes();

        std::cout << std::fixed << std::setprecision(4);
        for (const char* instrument : {"GBPUSD", "EURUSD"}) {
            const auto& quote = snapshot.at(instrument);
            std::cout << instrument
                      << " | bid " << quote.bestBidPrice
                      << " (" << quote.bestBidSource << ")"
                      << " | offer " << quote.bestOfferPrice
                      << " (" << quote.bestOfferSource << ")\n";
        }
    } catch (const std::exception& error) {
        std::cerr << "Demo failed: " << error.what() << '\n';
        return 1;
    }

    return 0;
}