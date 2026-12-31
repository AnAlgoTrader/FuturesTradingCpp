#pragma once

#include <atomic>
#include <thread>

#include "footprint/Analyzer.h"
#include "market/MarketState.h"
#include "ui/WindowManager.h"

namespace app {
    // Sends the market state to the futures window, like the timers in TradingApp.cs.
    class Publisher {
    public:
        Publisher(ui::WindowManager &windows, market::MarketState &state, const std::atomic<int> &demoPosition)
            : windows_(windows), state_(state), position_(demoPosition) {}

        void start();
        void stop() { thread_.request_stop(); }

    private:
        ui::WindowManager &windows_;
        market::MarketState &state_;
        const std::atomic<int> &position_; // always 0 until orders are ported
        footprint::Analyzer analyzer_;
        std::jthread thread_;
    };
}
