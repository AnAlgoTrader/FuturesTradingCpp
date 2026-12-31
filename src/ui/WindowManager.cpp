#include "ui/WindowManager.h"

#include <climits>
#include <filesystem>
#include <stdexcept>
#include <string_view>

namespace ui {
    namespace {
        // Photino needs a URL, so resolve wwwroot next to the executable.
        std::string pageUrl(const std::string &page) {
            const auto path = std::filesystem::read_symlink("/proc/self/exe").parent_path() / "wwwroot" / page;
            if (!std::filesystem::exists(path)) throw std::runtime_error("Missing page: " + path.string());
            char *uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
            std::string result = uri ? uri : "";
            g_free(uri);
            return result;
        }

        template<typename F>
        void call(const F &callback) {
            if (callback) callback();
        }
    }

    WindowManager *WindowManager::instance_ = nullptr;

    WindowManager::WindowManager() { instance_ = this; }

    WindowManager::~WindowManager() {
        options_.view.reset();
        futures_.view.reset();
        instance_ = nullptr;
    }

    void WindowManager::create(Window &window, const std::string &title, const std::string &page,
                               Photino *parent, WebMessageReceivedCallback onMessage, ClosingCallback onClose) {
        std::string titleText = title;
        std::string url = pageUrl(page);

        PhotinoInitParams params{};
        params.Size = sizeof(PhotinoInitParams);
        params.Title = titleText.data();
        params.StartUrl = url.data();
        params.ParentInstance = parent;
        params.WebMessageReceivedHandler = reinterpret_cast<WebMessageReceivedCallback *>(onMessage);
        params.ClosingHandler = reinterpret_cast<ClosingCallback *>(onClose);
        params.Width = 1280;
        params.Height = 800;
        params.MinWidth = 800;
        params.MinHeight = 600;
        params.MaxWidth = INT_MAX;
        params.MaxHeight = INT_MAX;
        params.Zoom = 100;
        params.Maximized = true;
        params.Resizable = true;
        params.ContextMenuEnabled = true;
        params.ZoomEnabled = true;
        params.DevToolsEnabled = true;
        params.WebSecurityEnabled = true;
        params.SmoothScrollingEnabled = true;

        window.view = std::make_unique<Photino>(&params);
        window.open = true;
    }

    void WindowManager::openFuturesWindow(const std::string &marketName) {
        create(futures_, "Footprint Trader - " + marketName, "futures.html", nullptr,
               &futuresMessage, &futuresClosing);
    }

    void WindowManager::openOptionsWindow(const std::string &marketName) {
        if (options_.view) return;
        create(options_, "Options Trader - " + marketName, "options.html", futures_.view.get(),
               &optionsMessage, &optionsClosing);
    }

    void WindowManager::run() {
        if (futures_.view) futures_.view->WaitForExit();
    }

    void WindowManager::sendFuturesUpdate(const std::string &type, const Json &data) {
        post(futures_, type, data);
    }

    void WindowManager::sendOptionsUpdate(const std::string &type, const Json &data) {
        post(options_, type, data);
    }

    // WebKit may only be touched on the UI thread. Queue the message there without
    // blocking the caller: Photino::Invoke deadlocks if the UI thread calls it.
    void WindowManager::post(Window &window, const std::string &type, const Json &data) {
        struct Pending {
            Window *window;
            std::string text;
        };
        auto *pending = new Pending{&window, Json{{"Type", type}, {"Data", data}}.dump()};
        g_idle_add_full(G_PRIORITY_DEFAULT, +[](gpointer raw) -> gboolean {
            auto *p = static_cast<Pending *>(raw);
            if (p->window->open) p->window->view->SendWebMessage(p->text.data());
            return G_SOURCE_REMOVE;
        }, pending, +[](gpointer raw) { delete static_cast<Pending *>(raw); });
    }

    // Closing either window closes the application.
    bool WindowManager::handleClosing(Window &closing, Window &other) {
        closing.open = false;
        if (!closing_) {
            closing_ = true;
            call(onClosing);
            if (other.open) other.view->Close();
        }
        return false; // false lets the window close
    }

    bool WindowManager::futuresClosing() {
        return instance_->handleClosing(instance_->futures_, instance_->options_);
    }

    bool WindowManager::optionsClosing() {
        return instance_->handleClosing(instance_->options_, instance_->futures_);
    }

    void WindowManager::futuresMessage(AutoString message) {
        const std::string_view text = message;
        if (text == "applicationReady") call(instance_->onApplicationReady);
        else if (text == "buy") call(instance_->onBuyRequested);
        else if (text == "sell") call(instance_->onSellRequested);
        else if (text == "closeTrade") call(instance_->onCloseTradeRequested);
    }

    void WindowManager::optionsMessage(AutoString message) {
        if (std::string_view(message) == "optionsReady") {
            call(instance_->onOptionsReady);
            return;
        }
        const Json command = Json::parse(message, nullptr, false);
        if (!command.is_object() || !command.contains("action")) return;
        const auto &action = command["action"];
        if (action == "stageSpread" && instance_->onSpreadStaged) instance_->onSpreadStaged(command);
        else if (action == "tradeSpread" && instance_->onSpreadTradeRequested)
            instance_->onSpreadTradeRequested(command);
    }
}
