#include "footprint/SignalDetector.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace footprint {
    namespace {
        enum class Type { SAB, BAB, BXH, SXH, BRK, BRD, FBO, FBD };

        // Per-bar totals, computed once.
        struct Totals {
            Quantity delta, volume;
        };

        template<typename Selector>
        std::vector<Quantity> rollingMedian(const std::vector<Bar> &bars, int window, Selector select) {
            std::vector<Quantity> result(bars.size(), 0);
            const int size = std::max(1, window);
            std::vector<Quantity> values;
            for (int i = 0; i < static_cast<int>(bars.size()); ++i) {
                values.clear();
                for (int j = std::max(0, i - size); j < i; ++j) values.push_back(select(j));
                if (values.empty()) continue;
                std::ranges::sort(values);
                const auto middle = values.size() / 2;
                result[i] = values.size() % 2 == 1 ? values[middle] : (values[middle - 1] + values[middle]) / 2;
            }
            return result;
        }

        int sign(double value) { return (value > 0) - (value < 0); }

        int trendDirection(const std::vector<Bar> &bars, int i, const SignalSettings &s, Quantity medRange) {
            const int k = std::max(1, s.trendLookbackBars);
            if (i < k || medRange <= 0) return 0;

            const double net = bars[i].close - bars[i - k].close;
            if (std::abs(net) < s.trendRangeMultiple * toDouble(medRange)) return 0;

            double path = 0, favorable = 0;
            double high = std::numeric_limits<double>::lowest();
            double low = std::numeric_limits<double>::max();
            for (int j = i - k + 1; j <= i; ++j) {
                const double step = bars[j].close - bars[j - 1].close;
                path += std::abs(step);
                if (sign(step) == sign(net)) ++favorable;
                high = std::max(high, bars[j].high);
                low = std::min(low, bars[j].low);
            }

            if (path <= 0) return 0;
            if (std::abs(net) / path < s.trendEfficiencyMin) return 0;
            if (favorable / k < s.trendConsistencyMin) return 0;

            const double location = high > low ? (bars[i].close - low) / (high - low) : 0.5;
            const bool atEdge = net > 0 ? location >= s.trendCloseLocationMin
                                        : location <= 1 - s.trendCloseLocationMin;
            return atEdge ? sign(net) : 0;
        }

        int classifyBreakout(const std::vector<Bar> &bars, const Totals &totals, int i, const SignalSettings &s,
                             Quantity medAbsDelta, Quantity medVolume, double &level) {
            level = 0;
            const int lookback = std::max(1, s.breakoutLookback);
            if (i < lookback) return 0;

            const Quantity floor = scale(s.deltaFloorRatio, medAbsDelta);
            if (medVolume > 0 && !atLeast(totals.volume, s.breakoutMinVolumeRatio, medVolume)) return 0;

            double priorHigh = std::numeric_limits<double>::lowest();
            double priorLow = std::numeric_limits<double>::max();
            for (int j = i - lookback; j < i; ++j) {
                priorHigh = std::max(priorHigh, bars[j].high);
                priorLow = std::min(priorLow, bars[j].low);
            }

            if (bars[i].close > priorHigh && totals.delta >= floor) {
                level = priorHigh;
                return 1;
            }
            if (bars[i].close < priorLow && totals.delta <= -floor) {
                level = priorLow;
                return -1;
            }
            return 0;
        }

        // A climax: same-direction delta twice, volume and range expand, close near the extreme.
        bool isExhaustion(const std::vector<Bar> &bars, const std::vector<Totals> &totals, int i,
                          const SignalSettings &s, Quantity medRange, bool bullish) {
            if (i < 1 || medRange <= 0) return false;
            const Bar &bar = bars[i];
            const double range = bar.high - bar.low;
            if (range <= 0 || !atLeast(toQuantity(range), s.exhaustionRangeRatio, medRange)) return false;
            if (!atLeast(totals[i].volume, s.exhaustionVolumeRatio, totals[i - 1].volume)) return false;

            const double closeFromLow = (bar.close - bar.low) / range;
            if (bullish)
                return totals[i - 1].delta < 0 && totals[i].delta < 0 && bar.close < bar.open && closeFromLow <= 0.4;
            return totals[i - 1].delta > 0 && totals[i].delta > 0 && bar.close > bar.open && closeFromLow >= 0.6;
        }

        // Aggressive volume at the rejected extreme must dominate the other side.
        bool hasExtremeImbalance(const Bar &bar, Quantity volume, double extreme, double tickSize,
                                 const SignalSettings &s, bool aggressiveOnBid) {
            const Level *best = nullptr;
            double bestDistance = std::numeric_limits<double>::max();
            for (const auto &level: bar.levels) {
                const double distance = std::abs(level.price - extreme);
                if (distance >= bestDistance) continue;
                bestDistance = distance;
                best = &level;
            }
            if (!best || bestDistance > tickSize * 0.5 + 1e-9) return false;

            const Quantity aggressive = aggressiveOnBid ? best->bid : best->ask;
            const Quantity passive = aggressiveOnBid ? best->ask : best->bid;
            return atLeast(aggressive, s.extremeVolumeRatio, volume) && atLeast(aggressive, s.imbalanceRatio, passive);
        }
    }

    std::map<std::int64_t, std::vector<Signal>> detectSignals(const std::vector<Bar> &completed, double tickSize,
                                                              const SignalSettings &settings) {
        std::map<std::int64_t, std::vector<Signal>> result;
        const int n = static_cast<int>(completed.size());
        if (n == 0 || tickSize <= 0) return result;

        std::vector<Totals> totals;
        totals.reserve(n);
        for (const auto &bar: completed) totals.push_back({bar.delta(), bar.volume()});

        const int window = settings.speedMedianWindow;
        const auto medAbsDelta = rollingMedian(completed, window, [&](int j) { return std::llabs(totals[j].delta); });
        const auto medVolume = rollingMedian(completed, window, [&](int j) { return totals[j].volume; });
        const auto medRange = rollingMedian(completed, window, [&](int j) {
            return toQuantity(completed[j].high - completed[j].low);
        });
        const int warmup = std::max(1, settings.speedMinBars);

        // Breakouts first, because fades refer to them.
        std::vector<int> breakout(n, 0);
        std::vector<double> breakoutLevel(n, 0);
        for (int i = 0; i < n; ++i) {
            if (i < warmup || medAbsDelta[i] <= 0) continue;
            breakout[i] = classifyBreakout(completed, totals[i], i, settings, medAbsDelta[i], medVolume[i],
                                           breakoutLevel[i]);
        }

        // A fade is tagged only on the first close back inside the prior range.
        std::vector<int> fade(n, 0); // direction of the faded breakout
        for (int j = 0; j < n; ++j) {
            if (breakout[j] == 0) continue;
            for (int k = 1; k <= std::max(1, settings.fadeWindowBars) && j + k < n; ++k) {
                const double close = completed[j + k].close;
                if (!(breakout[j] > 0 ? close < breakoutLevel[j] : close > breakoutLevel[j])) continue;
                fade[j + k] = breakout[j];
                break;
            }
        }

        std::map<Type, int> lastEmitted;
        const auto emit = [&](int i, Type type, const char *acronym, const char *tone) {
            if (const auto found = lastEmitted.find(type);
                found != lastEmitted.end() && i - found->second < std::max(1, settings.repeatControlBars))
                return;
            result[completed[i].id].push_back({acronym, tone});
            lastEmitted[type] = i;
        };

        for (int i = 0; i < n; ++i) {
            if (i < warmup || medAbsDelta[i] <= 0) continue;

            const Bar &bar = completed[i];
            const int trend = trendDirection(completed, i, settings, medRange[i]);
            const Quantity deltaFloor = scale(settings.deltaFloorRatio, medAbsDelta[i]);
            const double range = bar.high - bar.low;
            const double lowerWick = range > 0 ? (std::min(bar.open, bar.close) - bar.low) / range : 0;
            const double upperWick = range > 0 ? (bar.high - std::max(bar.open, bar.close)) / range : 0;

            if (trend < 0 && totals[i].delta <= -deltaFloor && lowerWick >= settings.absorptionWickRatio &&
                hasExtremeImbalance(bar, totals[i].volume, bar.low, tickSize, settings, true))
                emit(i, Type::SAB, "SAB", "bullish");
            if (trend > 0 && totals[i].delta >= deltaFloor && upperWick >= settings.absorptionWickRatio &&
                hasExtremeImbalance(bar, totals[i].volume, bar.high, tickSize, settings, false))
                emit(i, Type::BAB, "BAB", "bearish");

            if (trend < 0 && isExhaustion(completed, totals, i, settings, medRange[i], true))
                emit(i, Type::SXH, "SXH", "bullish");
            if (trend > 0 && isExhaustion(completed, totals, i, settings, medRange[i], false))
                emit(i, Type::BXH, "BXH", "bearish");

            if (breakout[i] > 0) emit(i, Type::BRK, "BRK", "bullish");
            else if (breakout[i] < 0) emit(i, Type::BRD, "BRD", "bearish");

            if (fade[i] > 0) emit(i, Type::FBO, "FBO", "bearish");
            else if (fade[i] < 0) emit(i, Type::FBD, "FBD", "bullish");
        }
        return result;
    }
}
