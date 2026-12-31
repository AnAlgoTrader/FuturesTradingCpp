#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <optional>
#include <string>

#include "app/Publisher.h"
#include "demo/DemoFeed.h"
#include "market/LiveFeed.h"
#include "ui/WindowManager.h"

int main(int argc, char **argv) {
    // WebKitGTK's DMA-BUF renderer can leave a blank window on NVIDIA under X11.
    // An existing user setting is preserved. Must run before the first window.
    if (!std::getenv("WEBKIT_DMABUF_RENDERER_FORCE_SHM") && !std::getenv("WEBKIT_DISABLE_DMABUF_RENDERER"))
        setenv("WEBKIT_DMABUF_RENDERER_FORCE_SHM", "1", 0);

    try {
        ConnectionOptions options; // 127.0.0.1:4002, client id 0
        options.connectOptions = "+PACEAPI";
        bool demoMode = false;
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if (argument == "--demo") demoMode = true;
            else if (argument == "--host" && i + 1 < argc) options.host = argv[++i];
            else if (argument == "--port" && i + 1 < argc) options.port = std::stoi(argv[++i]);
            else if (argument == "--client-id" && i + 1 < argc) options.clientId = std::stoi(argv[++i]);
            else {
                std::fprintf(stderr, "Usage: %s [--demo] [--host H] [--port N] [--client-id N]\n", argv[0]);
                return 2;
            }
        }

        const auto profile = footprint::esMes();
        const std::string name = profile.displayName;

        // Declared in this order so the feeds stop before what they write to.
        market::MarketState state(profile);
        ui::WindowManager windows;
        std::atomic<int> demoPosition{0};
        app::Publisher publisher(windows, state, demoPosition);
        std::optional<demo::DemoFeed> demoFeed;
        std::optional<market::LiveFeed> liveFeed;

        const auto log = [](const std::string &text) { std::fprintf(stderr, "[ui] %s\n", text.c_str()); };
        const auto order = [&](const std::string &what, int quantity) {
            if (demoMode) demoPosition = quantity;
            log(what + (demoMode ? " (demo)" : " ignored: orders are not ported yet"));
        };

        windows.onApplicationReady = [&] {
            log("futures window ready");
            windows.sendFuturesUpdate("MARKET_INFO", {
                {"displayName", name}, {"dataSymbol", profile.dataSymbol}, {"tradeSymbol", profile.tradeSymbol},
                {"exchange", profile.exchange}, {"priceDecimals", profile.priceDecimals},
                {"barIntervalSeconds", profile.barIntervalSeconds}, {"currencySign", profile.currencySign}});
            if (demoMode && !demoFeed) demoFeed.emplace(state).start();
            if (!demoMode && !liveFeed) liveFeed.emplace(state, options).start();
            publisher.start();
            windows.openOptionsWindow(name);
        };
        windows.onBuyRequested = [&] { order("buy", 1); };
        windows.onSellRequested = [&] { order("sell", -1); };
        windows.onCloseTradeRequested = [&] { order("close trade", 0); };
        windows.onOptionsReady = [&] {
            // Never show made-up option prices next to a live chart.
            if (demoMode) windows.sendOptionsUpdate("OPTIONS_CHAIN", demo::DemoFeed::optionsChain());
            else windows.sendOptionsUpdate("OPTIONS_ERROR", {{"message", "The option chain is not ported yet."}});
        };
        windows.onSpreadStaged = [&](const ui::Json &command) {
            if (!demoMode) return;
            auto quote = command;
            quote.update({{"shortBid", 12.0}, {"shortAsk", 12.3}, {"longBid", 9.0}, {"longAsk", 9.3},
                          {"updatedAt", "demo"}});
            windows.sendOptionsUpdate("OPTIONS_SPREAD_STATUS", {{"state", "Live"}});
            windows.sendOptionsUpdate("OPTIONS_SPREAD_QUOTE", quote);
        };
        windows.onSpreadTradeRequested = [&](const ui::Json &) {
            log("trade spread ignored: orders are not ported yet");
        };
        windows.onClosing = [&] { publisher.stop(); };

        windows.openFuturesWindow(name);
        windows.run();
        publisher.stop();
    } catch (const std::exception &error) {
        std::fprintf(stderr, "Fatal: %s\n", error.what());
        return 1;
    }
}
