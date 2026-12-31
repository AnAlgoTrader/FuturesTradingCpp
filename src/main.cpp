#include <cstdio>
#include <cstdlib>
#include <exception>
#include <optional>
#include <string>

#include "app/Publisher.h"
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
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if (argument == "--host" && i + 1 < argc) options.host = argv[++i];
            else if (argument == "--port" && i + 1 < argc) options.port = std::stoi(argv[++i]);
            else if (argument == "--client-id" && i + 1 < argc) options.clientId = std::stoi(argv[++i]);
            else {
                std::fprintf(stderr, "Usage: %s [--host H] [--port N] [--client-id N]\n", argv[0]);
                return 2;
            }
        }

        const auto profile = footprint::esMes();
        const std::string name = profile.displayName;

        // Declared in this order so the feed stops before what it writes to.
        market::MarketState state(profile);
        ui::WindowManager windows;
        app::Publisher publisher(windows, state);
        std::optional<market::LiveFeed> liveFeed;

        const auto log = [](const std::string &text) { std::fprintf(stderr, "[ui] %s\n", text.c_str()); };
        const auto order = [&](const std::string &what) {
            log(what + " ignored: orders are not ported yet");
        };

        windows.onApplicationReady = [&] {
            log("futures window ready");
            windows.sendFuturesUpdate("MARKET_INFO", {
                {"displayName", name}, {"dataSymbol", profile.dataSymbol}, {"tradeSymbol", profile.tradeSymbol},
                {"exchange", profile.exchange}, {"priceDecimals", profile.priceDecimals},
                {"barIntervalSeconds", profile.barIntervalSeconds}, {"currencySign", profile.currencySign}});
            if (!liveFeed) liveFeed.emplace(state, options).start();
            publisher.start();
            windows.openOptionsWindow(name);
        };
        windows.onBuyRequested = [&] { order("buy"); };
        windows.onSellRequested = [&] { order("sell"); };
        windows.onCloseTradeRequested = [&] { order("close trade"); };
        windows.onOptionsReady = [&] {
            windows.sendOptionsUpdate("OPTIONS_ERROR", {{"message", "The option chain is not ported yet."}});
        };
        windows.onSpreadStaged = [&](const ui::Json &) {
            log("stage spread ignored: options are not ported yet");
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
