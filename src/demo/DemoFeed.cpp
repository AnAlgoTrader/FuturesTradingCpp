#include "demo/DemoFeed.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

namespace demo {
    using ui::Json;

    namespace {
        Json makeBar(int index, double phase) {
            const double open = 6000.0 + std::round(std::sin(index * 0.6) * 12) * 0.25;
            const double close = open + std::round(std::sin(index * 1.3 + phase) * 6) * 0.25;
            Json rows = Json::array();
            int volume = 0, delta = 0;
            for (double price = std::max(open, close) + 0.75; price >= std::min(open, close) - 0.75; price -= 0.25) {
                const int bid = 20 + static_cast<int>(std::abs(std::sin(price * 7 + index + phase)) * 180);
                const int ask = 20 + static_cast<int>(std::abs(std::cos(price * 5 + index + phase)) * 180);
                volume += bid + ask;
                delta += ask - bid;
                rows.push_back({{"price", price}, {"bid", bid}, {"ask", ask},
                                {"bidBar", bid / 200.0}, {"askBar", ask / 200.0}});
            }
            const std::string label = "demo " + std::to_string(index + 1);
            return {{"id", label}, {"label", label}, {"open", open}, {"close", close}, {"rows", rows},
                    {"footer", {{{"text", std::to_string(delta)}}, {{"text", std::to_string(volume)}}}}};
        }
    }

    void DemoFeed::start() {
        if (thread_.joinable()) return;
        thread_ = std::jthread([this](const std::stop_token &stop) {
            for (int tick = 0; !stop.stop_requested(); ++tick) {
                Json bars = Json::array();
                for (int i = 0; i < 11; ++i) bars.push_back(makeBar(i, 0));
                bars.push_back(makeBar(11, tick * 0.3));
                const double last = bars.back()["close"];
                windows_.sendFuturesUpdate("FOOTPRINT_SNAPSHOT", {
                    {"rowSize", 0.25}, {"priceDecimals", 2}, {"barIntervalSeconds", 30},
                    {"footerLabels", {"Delta", "Vol"}}, {"bars", bars},
                    {"context", {{"currentDelta", tick % 200 - 100}, {"deltaPercent", 4.2},
                                 {"currentVolume", 1500 + tick}, {"pocPrice", last},
                                 {"cumulativeDelta", 850}}}});
                windows_.sendFuturesUpdate("MARKET_DATA", {{"bid", last}, {"ask", last + 0.25}});
                const int quantity = position_;
                windows_.sendFuturesUpdate("POSITION_UPDATE", {
                    {"symbol", "MES"}, {"direction", quantity > 0 ? "BUY" : quantity < 0 ? "SELL" : ""},
                    {"netQuantity", quantity}, {"averagePrice", quantity ? 6000.0 : 0.0},
                    {"currentPrice", last}, {"pointsPnL", (last - 6000.0) * (quantity < 0 ? -1 : 1)},
                    {"unrealizedPnL", (last - 6000.0) * quantity * 5}});
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        });
    }

    void DemoFeed::stop() {
        thread_.request_stop();
    }

    Json DemoFeed::optionsChain() {
        Json rows = Json::array();
        for (int i = -15; i <= 15; ++i) {
            const double call = std::max(0.5, 20.0 - i * 2.0), put = std::max(0.5, 20.0 + i * 2.0);
            rows.push_back({{"strike", 6000 + i * 5}, {"callBid", call}, {"callAsk", call + 0.3},
                            {"callIv", 0.14}, {"callDelta", 0.5 - i * 0.03}, {"callGamma", 0.004},
                            {"callOpenInterest", 1200 + i * 30}, {"putBid", put}, {"putAsk", put + 0.3},
                            {"putIv", 0.15}, {"putDelta", -0.5 - i * 0.03}, {"putGamma", 0.004},
                            {"putOpenInterest", 1100 - i * 25}, {"gex", i * 1.5e7}});
        }
        return {{"symbol", "SPXW DEMO"}, {"expirationDate", "demo"}, {"underlyingPrice", 6001.0},
                {"updatedAt", "demo data"}, {"rows", rows}};
    }
}
