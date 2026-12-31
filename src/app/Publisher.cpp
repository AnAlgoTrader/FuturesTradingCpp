#include "app/Publisher.h"

#include <chrono>

#include "footprint/RenderBuilder.h"

namespace app {
    void Publisher::start() {
        if (thread_.joinable()) return;
        thread_ = std::jthread([this](const std::stop_token &stop) {
            const auto &profile = state_.profile;
            market::Prices sent;
            for (int tick = 0; !stop.stop_requested(); ++tick) {
                const auto prices = state_.prices();
                // Quotes: at most ten updates a second.
                if ((prices.bid > 0 || prices.ask > 0) && (prices.bid != sent.bid || prices.ask != sent.ask)) {
                    windows_.sendFuturesUpdate("MARKET_DATA", {{"bid", prices.bid}, {"ask", prices.ask}});
                    sent = prices;
                }
                // Chart and position: once a second.
                if (tick % 10 == 0) {
                    const auto snapshot = state_.classifier.snapshot();
                    if (snapshot.current || !snapshot.completed.empty())
                        windows_.sendFuturesUpdate("FOOTPRINT_SNAPSHOT", footprint::buildRender(
                            snapshot, profile.tickSize, prices.current, profile, &analyzer_));
                    const int quantity = position_;
                    const double entry = 6000.0; // demo positions only
                    windows_.sendFuturesUpdate("POSITION_UPDATE", {
                        {"symbol", profile.tradeSymbol},
                        {"direction", quantity > 0 ? "BUY" : quantity < 0 ? "SELL" : ""},
                        {"netQuantity", quantity}, {"averagePrice", quantity ? entry : 0.0},
                        {"currentPrice", prices.current},
                        {"pointsPnL", quantity ? (prices.current - entry) * (quantity < 0 ? -1 : 1) : 0.0},
                        {"unrealizedPnL", (prices.current - entry) * quantity * profile.tradeMultiplier}});
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        });
    }
}
