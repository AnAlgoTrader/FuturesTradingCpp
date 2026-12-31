#include "Photino.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#if defined(__linux__)
#include <stdlib.h>
#endif

namespace fs = std::filesystem;

static void configureWebKitForNvidiaLinux() {
#if defined(__linux__)
    const char* forceShm = std::getenv("WEBKIT_DMABUF_RENDERER_FORCE_SHM");
    const char* disable = std::getenv("WEBKIT_DISABLE_DMABUF_RENDERER");
    if (forceShm != nullptr || disable != nullptr) {
        return;
    }
    // See FuturesTrading/FootPrintTrader/Program.cs for rationale.
    setenv("WEBKIT_DMABUF_RENDERER_FORCE_SHM", "1", 0);
#endif
}

static std::string fileUrl(const fs::path& p) {
    // Photino/WebKit expects a URL. Use file:// + absolute path.
    return std::string("file://") + fs::absolute(p).string();
}

static fs::path findWwwRoot() {
    // Prefer wwwroot next to the executable (packaged/build output), then the
    // project's own source wwwroot.
    std::error_code ec;
    const fs::path exeDir = fs::weakly_canonical(fs::path("/proc/self/exe"), ec).parent_path();
    const std::vector<fs::path> candidates = {
        exeDir / "wwwroot",
        exeDir / "../wwwroot",
        exeDir / "../../wwwroot",
        fs::path("/home/oce/Source/FuturesTradingCpp/wwwroot"),
        fs::current_path() / "wwwroot",
    };
    for (const auto& c : candidates) {
        std::error_code e2;
        if (fs::exists(c / "futures.html", e2)) return fs::weakly_canonical(c, e2);
    }
    throw std::runtime_error("Could not locate wwwroot/futures.html (looked next to executable and in FuturesTradingCpp/wwwroot).");
}

int main() {
    try {
        configureWebKitForNvidiaLinux();

        const fs::path wwwroot = findWwwRoot();
        std::cout << "[cpp] wwwroot: " << wwwroot << std::endl;

        std::atomic<bool> closing{false};
        std::unique_ptr<PhotinoWindow> optionsWindow;

        PhotinoWindow::Options futuresOpts;
        futuresOpts.title = "Footprint Trader - (C++ Step 1)";
        futuresOpts.startUrl = fileUrl(wwwroot / "futures.html");
        futuresOpts.width = 1280;
        futuresOpts.height = 800;
        futuresOpts.minWidth = 800;
        futuresOpts.minHeight = 600;
        futuresOpts.useOsDefaultSize = false;
        futuresOpts.maximized = true;
        futuresOpts.resizable = true;

        PhotinoWindow futures(futuresOpts);

        futures.setWebMessageHandler([&](std::string msg) {
            std::cout << "[futures] " << msg << std::endl;

            if (msg == "applicationReady") {
                // Minimal fake market info so the UI labels render.
                const std::string marketInfo =
                    "{\"Type\":\"MARKET_INFO\",\"Data\":{"
                    "\"displayName\":\"E-mini S&P 500 (ES)\","
                    "\"dataSymbol\":\"ES\","
                    "\"tradeSymbol\":\"MES\","
                    "\"exchange\":\"CME\","
                    "\"priceDecimals\":2,"
                    "\"barIntervalSeconds\":30,"
                    "\"currencySign\":\"$\"}}";
                futures.sendWebMessage(marketInfo);

                if (!optionsWindow) {
                    PhotinoWindow::Options opts;
                    opts.title = "Options Trader - (C++ Step 1)";
                    opts.startUrl = fileUrl(wwwroot / "options.html");
                    opts.width = 1280;
                    opts.height = 800;
                    opts.minWidth = 800;
                    opts.minHeight = 600;
                    opts.useOsDefaultSize = false;
                    opts.maximized = true;
                    opts.parent = &futures;

                    // Create on a separate thread because WaitForClose() blocks.
                    // Step 1: keep it simple; just open and detach a waiter.
                    auto* opt = new PhotinoWindow(opts);
                    optionsWindow.reset(opt);
                    opt->setWebMessageHandler([](std::string m) {
                        std::cout << "[options] " << m << std::endl;
                    });
                    opt->setClosingHandler([&]() {
                        if (!closing.exchange(true)) {
                            closing.store(false); // allow reopening later? no, keep simple
                        }
                        return true;
                    });
                    std::thread([opt]() {
                        opt->waitForClose();
                    }).detach();
                }
                return;
            }

            // Step 1: just echo button actions to stdout.
        });

        futures.setClosingHandler([&]() {
            if (closing.exchange(true)) return true;
            if (optionsWindow) {
                try { optionsWindow->close(); } catch (...) {}
            }
            return true;
        });

        std::cout << "[cpp] Futures window started. Waiting for close..." << std::endl;
        futures.waitForClose();

        // Give options thread a moment to exit cleanly.
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        optionsWindow.reset();
        std::cout << "[cpp] Exit." << std::endl;
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[cpp] fatal: " << ex.what() << std::endl;
        return 1;
    }
}
