#pragma once

#include <atomic>
#include <thread>

#include "ui/WindowManager.h"

namespace demo {
    // Fake data so the UI can be checked without TWS. Delete once IB is wired in.
    class DemoFeed {
    public:
        explicit DemoFeed(ui::WindowManager &windows) : windows_(windows) {}

        void start(); // futures data, from a background thread
        void stop();
        void setPosition(int quantity) { position_ = quantity; }
        static ui::Json optionsChain();

    private:
        ui::WindowManager &windows_;
        std::atomic<int> position_{0};
        std::jthread thread_;
    };
}
