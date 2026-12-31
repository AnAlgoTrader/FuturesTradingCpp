#include <cstdio>
#include <cstdlib>
#include <exception>

#include "demo/DemoFeed.h"
#include "ui/WindowManager.h"

int main() {
    // WebKitGTK's DMA-BUF renderer can leave a blank window on NVIDIA under X11.
    // An existing user setting is preserved. Must run before the first window.
    if (!std::getenv("WEBKIT_DMABUF_RENDERER_FORCE_SHM") && !std::getenv("WEBKIT_DISABLE_DMABUF_RENDERER"))
        setenv("WEBKIT_DMABUF_RENDERER_FORCE_SHM", "1", 0);

    const std::string market = "ES / MES";
    try {
        ui::WindowManager windows;
        demo::DemoFeed feed(windows);

        const auto log = [](const std::string &text) { std::fprintf(stderr, "[ui] %s\n", text.c_str()); };

        windows.onApplicationReady = [&] {
            log("futures window ready");
            windows.sendFuturesUpdate("MARKET_INFO", {
                {"displayName", market}, {"dataSymbol", "ES"}, {"tradeSymbol", "MES"}, {"exchange", "CME"},
                {"priceDecimals", 2}, {"barIntervalSeconds", 30}, {"currencySign", "$"}});
            feed.start();
            windows.openOptionsWindow(market);
        };
        windows.onBuyRequested = [&] { log("buy"); feed.setPosition(1); };
        windows.onSellRequested = [&] { log("sell"); feed.setPosition(-1); };
        windows.onCloseTradeRequested = [&] { log("close trade"); feed.setPosition(0); };
        windows.onOptionsReady = [&] {
            log("options window ready");
            windows.sendOptionsUpdate("OPTIONS_CHAIN", demo::DemoFeed::optionsChain());
        };
        windows.onSpreadStaged = [&](const ui::Json &command) {
            log("stage spread " + command.dump());
            auto quote = command;
            quote.update({{"shortBid", 12.0}, {"shortAsk", 12.3}, {"longBid", 9.0}, {"longAsk", 9.3},
                          {"updatedAt", "demo"}});
            windows.sendOptionsUpdate("OPTIONS_SPREAD_STATUS", {{"state", "Live"}});
            windows.sendOptionsUpdate("OPTIONS_SPREAD_QUOTE", quote);
        };
        windows.onSpreadTradeRequested = [&](const ui::Json &command) { log("trade spread " + command.dump()); };
        windows.onClosing = [&] { log("closing"); feed.stop(); };

        windows.openFuturesWindow(market);
        windows.run();
    } catch (const std::exception &error) {
        std::fprintf(stderr, "Fatal: %s\n", error.what());
        return 1;
    }
}
