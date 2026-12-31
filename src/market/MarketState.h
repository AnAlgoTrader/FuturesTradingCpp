#pragma once

#include <mutex>
#include <string>

#include "footprint/Classifier.h"
#include "footprint/MarketProfile.h"

namespace market {
    struct Prices {
        double bid = 0, ask = 0, current = 0;
    };

    // What the feed writes and the UI reads. Holds the tick handling of
    // Services/MarketData/MarketDataService.cs, independent of where ticks come from.
    class MarketState {
    public:
        explicit MarketState(const footprint::MarketProfile &profile)
            : profile(profile), classifier(profile.tickSize, profile.barIntervalSeconds) {}

        // Tick-by-tick bid/ask: drives the classifier and the prices.
        void onBidAsk(std::int64_t time, double bid, double ask) {
            classifier.onQuote(time, bid, ask);
            onQuote(bid, ask);
        }

        // Ordinary quotes: prices only.
        void onQuote(double bid, double ask) {
            if (!(bid > 0 || ask > 0)) return;
            const std::lock_guard lock(mutex_);
            if (bid > 0) prices_.bid = bid;
            if (ask > 0) prices_.ask = ask;
            prices_.current = prices_.bid > 0 && prices_.ask > 0 ? (prices_.bid + prices_.ask) / 2.0
                              : prices_.bid > 0                  ? prices_.bid
                                                                 : prices_.ask;
        }

        void onTrade(std::int64_t time, double price, footprint::Quantity size) {
            classifier.onTrade(time, price, size);
            if (!(price > 0)) return;
            const std::lock_guard lock(mutex_);
            prices_.current = price;
            if (prices_.bid <= 0 && prices_.ask <= 0) { // no quotes yet
                prices_.bid = price - profile.tickSize * 0.5;
                prices_.ask = price + profile.tickSize * 0.5;
            }
        }

        Prices prices() const {
            const std::lock_guard lock(mutex_);
            return prices_;
        }

        void setContractExpiry(std::string expiry) {
            const std::lock_guard lock(mutex_);
            contractExpiry_ = std::move(expiry);
        }

        std::string contractExpiry() const {
            const std::lock_guard lock(mutex_);
            return contractExpiry_;
        }

        const footprint::MarketProfile profile;
        footprint::Classifier classifier;

    private:
        mutable std::mutex mutex_;
        Prices prices_;
        std::string contractExpiry_;
    };
}
