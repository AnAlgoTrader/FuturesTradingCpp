#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "Photino.h"
#include "json.hpp"

namespace ui {
    using Json = nlohmann::json;

    // Port of UI/WindowManager.cs. Create it and call run() on the main thread.
    // The send functions are safe to call from any thread. Only one instance may
    // exist, because Photino callbacks carry no user data.
    class WindowManager {
    public:
        WindowManager();
        ~WindowManager();
        WindowManager(const WindowManager &) = delete;
        WindowManager &operator=(const WindowManager &) = delete;

        std::function<void()> onApplicationReady;
        std::function<void()> onBuyRequested;
        std::function<void()> onSellRequested;
        std::function<void()> onCloseTradeRequested;
        std::function<void()> onOptionsReady;
        std::function<void(const Json &)> onSpreadStaged;
        std::function<void(const Json &)> onSpreadTradeRequested;
        std::function<void()> onClosing;

        void openFuturesWindow(const std::string &marketName);
        void openOptionsWindow(const std::string &marketName);
        void run(); // blocks until the futures window is gone

        void sendFuturesUpdate(const std::string &type, const Json &data);
        void sendOptionsUpdate(const std::string &type, const Json &data);

    private:
        struct Window {
            std::unique_ptr<Photino> view;
            bool open = false; // UI thread only
        };

        static void create(Window &window, const std::string &title, const std::string &page,
                           Photino *parent, WebMessageReceivedCallback onMessage, ClosingCallback onClose);
        void post(Window &window, const std::string &type, const Json &data);
        bool handleClosing(Window &closing, Window &other);

        static void futuresMessage(AutoString message);
        static void optionsMessage(AutoString message);
        static bool futuresClosing();
        static bool optionsClosing();

        static WindowManager *instance_;
        Window futures_;
        Window options_;
        bool closing_ = false;
    };
}
