#include "footprint/Classifier.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace footprint {
    namespace {
        constexpr double kEps = 1e-9;
    }

    Quantity Bar::delta() const {
        Quantity sum = 0;
        for (const auto &level: levels) sum += level.delta();
        return sum;
    }

    Quantity Bar::volume() const {
        Quantity sum = 0;
        for (const auto &level: levels) sum += level.total();
        return sum;
    }

    Classifier::Classifier(double tickSize, int barIntervalSeconds, int maxHistory, bool usePrevQuoteRule,
                           std::chrono::nanoseconds prevQuoteWindow)
        : tickSize_(tickSize), barIntervalSeconds_(std::max(1, barIntervalSeconds)), maxHistory_(maxHistory),
          usePrevQuoteRule_(usePrevQuoteRule), prevQuoteWindow_(prevQuoteWindow) {}

    void Classifier::onQuote(std::int64_t, double bid, double ask) {
        const std::lock_guard lock(mutex_);
        if (std::isnan(bid) || std::isnan(ask) || bid <= 0 || ask <= 0 || ask < bid) {
            ++rejectedQuotes_;
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!quote_) {
            quote_ = Quote{bid, ask, now};
        } else if (std::abs(quote_->bid - bid) > kEps || std::abs(quote_->ask - ask) > kEps) {
            prevQuote_ = quote_;
            quote_ = Quote{bid, ask, now};
        } // size-only updates keep the time of the last price change
    }

    void Classifier::onTrade(std::int64_t time, double price, Quantity size, bool unreported) {
        std::optional<Bar> finished;
        {
            const std::lock_guard lock(mutex_);
            if (std::isnan(price) || price <= 0 || size <= 0) {
                ++rejectedTrades_;
            } else if (unreported) {
                ++unreported_;
            } else {
                const auto arrival = std::chrono::steady_clock::now();
                finished = addTrade(time, price, size, classify(price, arrival));
            }
        }
        if (finished && onBarCompleted) onBarCompleted(*finished);
    }

    Snapshot Classifier::snapshot() const {
        const std::lock_guard lock(mutex_);
        Snapshot result{completed_, std::nullopt};
        if (count_ > 0) result.current = buildBar();
        return result;
    }

    ClassifierStats Classifier::stats() const {
        const std::lock_guard lock(mutex_);
        return {via_[Aggressor], via_[PrevQuote], via_[MidRule], via_[TickRule], via_[Carry],
                unreported_, rejectedQuotes_, rejectedTrades_};
    }

    void Classifier::resetStats() {
        const std::lock_guard lock(mutex_);
        via_.fill(0);
        unreported_ = rejectedQuotes_ = rejectedTrades_ = 0;
    }

    Classifier::Side Classifier::classify(double price, std::chrono::steady_clock::time_point arrival) {
        if (quote_) {
            const auto &q = *quote_;
            // 1. At or through the current bid/ask.
            if (price >= q.ask - kEps) return remember(price, Side::Buy, Aggressor);
            if (price <= q.bid + kEps) return remember(price, Side::Sell, Aggressor);

            // 2. The quote moved just before this print: test against the previous one.
            if (usePrevQuoteRule_ && prevQuote_ && arrival - q.changedAt <= prevQuoteWindow_) {
                if (price >= prevQuote_->ask - kEps) return remember(price, Side::Buy, PrevQuote);
                if (price <= prevQuote_->bid + kEps) return remember(price, Side::Sell, PrevQuote);
            }

            // 3. Inside the spread: side of mid.
            const double mid = (q.bid + q.ask) / 2.0;
            if (price > mid + kEps) return remember(price, Side::Buy, MidRule);
            if (price < mid - kEps) return remember(price, Side::Sell, MidRule);
        }

        // 4. Tick rule.
        if (!std::isnan(lastPrice_)) {
            if (price > lastPrice_) return remember(price, Side::Buy, TickRule);
            if (price < lastPrice_) return remember(price, Side::Sell, TickRule);
        }

        // 5. Same price: carry the previous side.
        return remember(price, lastSide_, Carry);
    }

    Classifier::Side Classifier::remember(double price, Side side, Via via) {
        ++via_[via];
        lastPrice_ = price;
        lastSide_ = side;
        return side;
    }

    std::optional<Bar> Classifier::addTrade(std::int64_t time, double price, Quantity size, Side side) {
        // TWS tick times are Unix seconds; fall back to the local clock if missing.
        const std::int64_t bucket = (time > 0 ? time : std::time(nullptr)) / barIntervalSeconds_;

        // Late trades from an earlier bucket stay in the current bar.
        std::optional<Bar> finished;
        if (count_ > 0 && bucket > bucket_) {
            finished = buildBar();
            completed_.push_back(*finished);
            if (static_cast<int>(completed_.size()) > maxHistory_) completed_.erase(completed_.begin());
            levels_.clear();
            count_ = 0;
            ++nextBarId_;
        }

        if (count_ == 0) {
            start_ = time;
            open_ = high_ = low_ = price;
            bucket_ = bucket;
        }
        end_ = time;
        close_ = price;
        high_ = std::max(high_, price);
        low_ = std::min(low_, price);
        ++count_;

        auto &level = levels_[static_cast<std::int64_t>(std::round(price / tickSize_))];
        (side == Side::Buy ? level.ask : level.bid) += size;
        return finished;
    }

    Bar Classifier::buildBar() const {
        Bar bar{count_, start_, end_, open_, high_, low_, close_, {}, nextBarId_};
        bar.levels.reserve(levels_.size());
        for (const auto &[ticks, volumes]: levels_)
            bar.levels.push_back({ticks * tickSize_, volumes.bid, volumes.ask});
        return bar;
    }
}
