#include "footprint/Analyzer.h"

#include <algorithm>
#include <limits>

namespace footprint {
    namespace {
        // First level with the most volume, or the close if the bar has no levels.
        double pointOfControl(const Bar &bar) {
            if (bar.levels.empty()) return bar.close;
            return std::ranges::max_element(bar.levels, {}, &Level::total)->price;
        }
    }

    OrderFlowContext Analyzer::analyze(const Snapshot &snapshot, double tickSize, const MarketProfile &market) {
        const std::lock_guard lock(mutex_);
        const auto &completed = snapshot.completed;
        const auto &current = snapshot.current;

        const Bar *bar = current ? &*current : completed.empty() ? nullptr : &completed.back();
        const Bar *previous = nullptr;
        if (current && !completed.empty()) previous = &completed.back();
        else if (!current && completed.size() > 1) previous = &completed[completed.size() - 2];
        if (!bar) return last_;

        OrderFlowContext result;
        result.pocPrice = pointOfControl(*bar);
        result.currentDelta = toDouble(bar->delta());
        result.currentVolume = bar->volume();
        result.deltaPercent = result.currentVolume > 0
                                  ? result.currentDelta / toDouble(result.currentVolume) * 100.0
                                  : 0.0;

        if (const double range = bar->high - bar->low; range > 1e-9) {
            const double position = (result.pocPrice - bar->low) / range;
            result.pocPosition = position >= 0.66 ? "High" : position <= 0.33 ? "Low" : "Middle";
        }

        if (previous) {
            const double previousPoc = pointOfControl(*previous);
            if (result.pocPrice > previousPoc + tickSize * 0.5) result.pocMigration = "▲ Up";
            else if (result.pocPrice < previousPoc - tickSize * 0.5) result.pocMigration = "▼ Down";
            else result.pocMigration = "→ Flat";
        }

        for (const auto &done: completed) {
            if (!processed_.insert(done.id).second) continue;
            sessionDelta_ += done.delta();
            window_.push_back({done.high, done.low, sessionDelta_, done.delta()});
            while (static_cast<int>(window_.size()) > market.divergenceWindowBars) window_.erase(window_.begin());
        }
        // Computed after registering, so the update that closes a bar includes it.
        result.cumulativeDelta = toDouble(sessionDelta_ + (current ? current->delta() : 0));

        computeDivergence(tickSize, market);
        result.deltaDivergence = divergence_;

        if (!completed.empty()) {
            const auto oldest = std::ranges::min_element(completed, {}, &Bar::id)->id;
            std::erase_if(processed_, [oldest](std::int64_t id) { return id < oldest; });
        }

        last_ = result;
        return result;
    }

    void Analyzer::computeDivergence(double tickSize, const MarketProfile &market) {
        divergence_ = "None";
        if (window_.size() < 3) return;

        const Point &latest = window_.back();
        double priorHigh = std::numeric_limits<double>::lowest();
        double priorLow = std::numeric_limits<double>::max();
        Quantity highCvd = 0, lowCvd = 0;

        for (std::size_t i = 0; i + 1 < window_.size(); ++i) {
            const Point &p = window_[i];
            if (p.high >= priorHigh) { priorHigh = p.high; highCvd = p.cvd; }
            if (p.low <= priorLow) { priorLow = p.low; lowCvd = p.cvd; }
        }

        const Quantity bearGap = scale(market.divergenceMinCvdGapRatio, std::llabs(highCvd));
        const Quantity bullGap = scale(market.divergenceMinCvdGapRatio, std::llabs(lowCvd));

        if (latest.high > priorHigh + tickSize * 0.5 && latest.cvd < highCvd - bearGap && latest.delta <= 0)
            divergence_ = "Bearish";
        else if (latest.low < priorLow - tickSize * 0.5 && latest.cvd > lowCvd + bullGap && latest.delta >= 0)
            divergence_ = "Bullish";
    }
}
