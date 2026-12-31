# FuturesTradingCpp

C++ port of [FuturesTrading](https://github.com/AnAlgoTrader/FuturesTrading) for Linux.

Current stage: **UI shell and footprint logic**. The chart runs the ported logic on
random ticks. There is no IB connection, and the buttons place no orders.

## Build and run

    sudo apt install build-essential cmake git pkg-config libgtk-3-dev libwebkit2gtk-4.1-dev libnotify-dev
    cmake -B build
    cmake --build build -j
    ./build/FootPrintTrader

## Tests

    ctest --test-dir build

This replays recorded ticks and compares the result with the output of the original
C# code. For a wider comparison (needs the .NET 10 SDK and the C# repository):

    tests/compare.sh ../FuturesTrading/FootPrintTrader
