# FuturesTradingCpp

C++ port of [FuturesTrading](https://github.com/AnAlgoTrader/FuturesTrading) for Linux.

Current stage: **UI shell only**. It shows the original web assets with demo data.
There is no IB connection, and the buttons place no orders.

## Build and run

    sudo apt install build-essential cmake git pkg-config libgtk-3-dev libwebkit2gtk-4.1-dev libnotify-dev
    cmake -B build
    cmake --build build -j
    ./build/FootPrintTrader
