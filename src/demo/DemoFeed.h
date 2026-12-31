#pragma once

#include <thread>

#include "market/MarketState.h"
#include "ui/WindowManager.h"

namespace demo {
    // Random ticks and a fake option chain, to run the UI without TWS (--demo).
    class DemoFeed {
    public:
        explicit DemoFeed(market::MarketState &state) : state_(state) {}

        void start();
        static ui::Json optionsChain();

    private:
        market::MarketState &state_;
        std::jthread thread_;
    };
}
