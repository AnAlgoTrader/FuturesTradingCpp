#include "demo/DemoFeed.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <random>


namespace demo {
    using ui::Json;

    void DemoFeed::start() {
        if (thread_.joinable()) return;
        thread_ = std::jthread([this](const std::stop_token &stop) {
            std::mt19937 random(std::random_device{}());
            const auto pick = [&](int low, int high) { return std::uniform_int_distribution(low, high)(random); };

            int ticks = 24000; // price in quarter points
            const auto trade = [&](std::int64_t time) {
                ticks += pick(-1, 1);
                state_.onBidAsk(time, ticks * 0.25, (ticks + 1) * 0.25);
                state_.onTrade(time, (ticks + pick(0, 1)) * 0.25, footprint::toQuantity(pick(1, 25)));
            };

            // Some history first, so the chart is not empty.
            const std::int64_t now = std::time(nullptr);
            const int interval = state_.profile.barIntervalSeconds;
            for (std::int64_t time = now - 40 * interval; time < now; ++time)
                for (int i = 0; i < 3; ++i) trade(time);

            while (!stop.stop_requested()) {
                for (int i = 0; i < 6; ++i) trade(std::time(nullptr));
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        });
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
