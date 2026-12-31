#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <vector>

#include "footprint/Quantity.h"

// Port of Domain/Footprint/{FootprintBarData,FootprintClassifier}.cs
namespace footprint {
    struct Level {
        double price = 0;
        Quantity bid = 0;
        Quantity ask = 0;

        Quantity total() const { return bid + ask; }
        Quantity delta() const { return ask - bid; }
    };

    struct Bar {
        int tradeCount = 0;
        std::int64_t startTime = 0;
        std::int64_t endTime = 0;
        double open = 0, high = 0, low = 0, close = 0;
        std::vector<Level> levels; // ascending price
        std::int64_t id = 0;       // unique per classifier; use as the bar key

        Quantity delta() const;
        Quantity volume() const;
    };

    struct Snapshot {
        std::vector<Bar> completed; // capped history, oldest first
        std::optional<Bar> current;
    };

    struct ClassifierStats {
        std::int64_t aggressor = 0, prevQuote = 0, midRule = 0, tickRule = 0, carry = 0;
        std::int64_t unreported = 0, rejectedQuotes = 0, rejectedTrades = 0;
    };

    // Builds time-bucket footprint bars from tick-by-tick data. Each trade is
    // classified against the last valid quote received before it (arrival order),
    // so call onQuote/onTrade in the order TWS delivers them. Thread-safe.
    class Classifier {
    public:
        Classifier(double tickSize, int barIntervalSeconds, int maxHistory = 200, bool usePrevQuoteRule = true,
                   std::chrono::nanoseconds prevQuoteWindow = std::chrono::milliseconds(50));

        void onQuote(std::int64_t time, double bid, double ask);
        void onTrade(std::int64_t time, double price, Quantity size, bool unreported = false);

        Snapshot snapshot() const;
        ClassifierStats stats() const;
        void resetStats();

        // Called outside the lock, on the thread that called onTrade. Set before feeding ticks.
        std::function<void(const Bar &)> onBarCompleted;

    private:
        enum class Side { Buy, Sell };
        enum Via { Aggressor, PrevQuote, MidRule, TickRule, Carry, ViaCount };
        struct Volumes { Quantity bid = 0, ask = 0; };
        struct Quote {
            double bid, ask;
            std::chrono::steady_clock::time_point changedAt; // last PRICE change
        };

        Side classify(double price, std::chrono::steady_clock::time_point arrival);
        Side remember(double price, Side side, Via via);
        std::optional<Bar> addTrade(std::int64_t time, double price, Quantity size, Side side);
        Bar buildBar() const;

        const double tickSize_;
        const std::int64_t barIntervalSeconds_;
        const int maxHistory_;
        const bool usePrevQuoteRule_;
        const std::chrono::nanoseconds prevQuoteWindow_;

        mutable std::mutex mutex_;
        std::vector<Bar> completed_;
        std::optional<Quote> quote_, prevQuote_;
        double lastPrice_ = std::numeric_limits<double>::quiet_NaN();
        Side lastSide_ = Side::Buy;
        std::array<std::int64_t, ViaCount> via_{};
        std::int64_t unreported_ = 0, rejectedQuotes_ = 0, rejectedTrades_ = 0;

        std::map<std::int64_t, Volumes> levels_; // keyed by price in ticks
        int count_ = 0;
        std::int64_t nextBarId_ = 1;
        std::int64_t start_ = 0, end_ = 0, bucket_ = 0;
        double open_ = 0, high_ = 0, low_ = 0, close_ = 0;
    };
}
