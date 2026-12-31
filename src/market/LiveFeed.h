#pragma once

#include <thread>

#include "IbClient.h"
#include "market/MarketState.h"

namespace market {
    // Read-only market data from TWS or IB Gateway. Places no orders.
    class LiveFeed {
    public:
        LiveFeed(MarketState &state, ConnectionOptions options)
            : state_(state), options_(std::move(options)) {}

        ~LiveFeed();

        // Connects and subscribes on a background thread, so the UI stays responsive.
        void start();

    private:
        void run();

        MarketState &state_;
        const ConnectionOptions options_;
        IbClient client_;
        std::jthread thread_;
    };
}
