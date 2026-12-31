#include "footprint/RenderBuilder.h"

#include <algorithm>
#include <cmath>
#include <ctime>

#include "footprint/SignalDetector.h"

namespace footprint {
    namespace {
        using Json = nlohmann::json;

        constexpr const char *kUp = "#2fcf93";
        constexpr const char *kDown = "#f0647b";
        constexpr const char *kPocBorder = "#f2b705";
        constexpr const char *kPriceBorder = "#ff8c1a";
        constexpr const char *kAskFill = "rgba(47,207,147,0.42)";
        constexpr const char *kBidFill = "rgba(240,100,123,0.42)";
        constexpr double kImbalanceRatio = 0.6;
        constexpr double kMinVolumeRatio = 0.1;

        // Whole sizes are written as integers, as C# writes decimals.
        Json number(Quantity q) {
            if (q % kOne == 0) return q / kOne;
            return toDouble(q);
        }

        std::string formatTime(std::int64_t unixSeconds, int barIntervalSeconds) {
            if (unixSeconds <= 0 || unixSeconds > 4102444800) return "";
            const auto time = static_cast<std::time_t>(unixSeconds);
            std::tm local{};
            localtime_r(&time, &local);
            char text[16];
            std::strftime(text, sizeof text, barIntervalSeconds < 60 ? "%H:%M:%S" : "%H:%M", &local);
            return text;
        }

        Json makeTag(const std::vector<Signal> &signals) {
            std::string text;
            bool bullish = false, bearish = false;
            for (const auto &signal: signals) {
                if (!text.empty()) text += " · ";
                text += signal.acronym;
                bullish |= signal.tone == "bullish";
                bearish |= signal.tone == "bearish";
            }
            if (bullish && !bearish)
                return {{"text", text}, {"color", kUp}, {"bgColor", "rgba(47, 207, 147, 0.22)"},
                        {"borderColor", "rgba(47, 207, 147, 0.75)"}};
            if (bearish && !bullish)
                return {{"text", text}, {"color", kDown}, {"bgColor", "rgba(240, 100, 123, 0.22)"},
                        {"borderColor", "rgba(240, 100, 123, 0.75)"}};
            return {{"text", text}, {"color", "#e4e8f0"}, {"bgColor", "rgba(138, 147, 166, 0.22)"},
                    {"borderColor", "rgba(138, 147, 166, 0.70)"}};
        }

        Json convertBar(const Bar &bar, int barIntervalSeconds) {
            Quantity maxSide = 0, maxTotal = 0;
            for (const auto &level: bar.levels) {
                maxSide = std::max({maxSide, level.bid, level.ask});
                maxTotal = std::max(maxTotal, level.total());
            }

            Json rows = Json::array();
            bool pocMarked = false;
            for (const auto &level: bar.levels) {
                Json row = {
                    {"price", std::round(level.price * 1e10) / 1e10},
                    {"bid", number(level.bid)},
                    {"ask", number(level.ask)},
                    {"bidBar", maxSide > 0 ? static_cast<double>(level.bid) / maxSide : 0.0},
                    {"askBar", maxSide > 0 ? static_cast<double>(level.ask) / maxSide : 0.0}};

                if (!pocMarked && level.total() == maxTotal) {
                    row["border"] = kPocBorder;
                    pocMarked = true;
                }
                if (level.total() > 0 && atLeast(level.total(), kMinVolumeRatio, maxTotal) &&
                    atLeast(std::llabs(level.delta()), kImbalanceRatio, level.total())) {
                    if (level.ask > level.bid) row["askFill"] = kAskFill;
                    else if (level.bid > level.ask) row["bidFill"] = kBidFill;
                }
                rows.push_back(std::move(row));
            }

            const Quantity delta = bar.delta();
            Json deltaCell = {{"text", toString(delta)}};
            if (delta != 0) deltaCell["color"] = delta > 0 ? kUp : kDown;

            return {
                {"id", std::to_string(bar.id)},
                {"label", formatTime(bar.startTime, barIntervalSeconds)},
                {"group", ""},
                {"open", bar.open}, {"high", bar.high}, {"low", bar.low}, {"close", bar.close},
                {"color", bar.close < bar.open ? kDown : kUp},
                {"rows", std::move(rows)},
                {"footer", Json::array({deltaCell, {{"text", toString(bar.volume())}}})}};
        }

        void markCurrentPrice(Json &bar, double price, double tickSize) {
            // nearbyint rounds halves to even, like C# Math.Round.
            const double rowPrice = std::nearbyint(price / tickSize) * tickSize;
            for (auto &row: bar["rows"]) {
                if (std::abs(row["price"].get<double>() - rowPrice) > tickSize * 0.5 + 1e-9) continue;
                row["priceBorder"] = kPriceBorder;
                return;
            }
        }
    }

    Json buildRender(const Snapshot &snapshot, double tickSize, double currentPrice,
                     const MarketProfile &market, Analyzer *analyzer) {
        const auto signals = detectSignals(snapshot.completed, tickSize, market.signals);

        Json bars = Json::array();
        for (const auto &bar: snapshot.completed) {
            Json rendered = convertBar(bar, market.barIntervalSeconds);
            if (const auto found = signals.find(bar.id); found != signals.end()) {
                const Json tag = makeTag(found->second);
                rendered["header"] = tag;
                rendered["candleFooter"] = tag;
            }
            bars.push_back(std::move(rendered));
        }
        if (snapshot.current) bars.push_back(convertBar(*snapshot.current, market.barIntervalSeconds));
        if (currentPrice > 0 && !bars.empty()) markCurrentPrice(bars.back(), currentPrice, tickSize);

        Json result = {
            {"rowSize", tickSize},
            {"priceDecimals", market.priceDecimals},
            {"barIntervalSeconds", market.barIntervalSeconds},
            {"footerLabels", {"Delta", "Vol"}},
            {"colors", {{"background", "#0f131a"}, {"text", "#e4e8f0"}, {"muted", "#8a93a6"},
                        {"grid", "#262d3b"}, {"up", kUp}, {"down", kDown},
                        {"bar", "rgba(130,150,210,0.18)"}}},
            {"bars", std::move(bars)}};

        if (analyzer) {
            const auto c = analyzer->analyze(snapshot, tickSize, market);
            result["context"] = {
                {"pocPrice", c.pocPrice}, {"currentDelta", c.currentDelta}, {"deltaPercent", c.deltaPercent},
                {"currentVolume", number(c.currentVolume)}, {"pocPosition", c.pocPosition},
                {"pocMigration", c.pocMigration}, {"cumulativeDelta", c.cumulativeDelta},
                {"deltaDivergence", c.deltaDivergence}};
        }
        return result;
    }
}
