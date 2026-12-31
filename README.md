# FuturesTradingCpp

C++ port of [FuturesTrading](https://github.com/AnAlgoTrader/FuturesTrading) for Linux.

Current stage: **live market data, read-only**. The chart is fed by TWS or IB Gateway.
Orders, positions and the option chain are not ported: the buttons do nothing.

## Build and run

    sudo apt install build-essential cmake git pkg-config libgtk-3-dev libwebkit2gtk-4.1-dev libnotify-dev libx11-dev libprotobuf-dev protobuf-compiler
    cmake -B build
    cmake --build build -j
    ./build/FootPrintTrader

Connects to IB Gateway on 127.0.0.1:4002 by default.

    ./build/FootPrintTrader --host 127.0.0.1 --port 4002 --client-id 0
    ./build/FootPrintTrader --demo    # random ticks, no IB needed

## Tests

    ctest --test-dir build

This replays recorded ticks and compares the result with the output of the original
C# code. For a wider comparison (needs the .NET 10 SDK and the C# repository):

    tests/compare.sh ../FuturesTrading/FootPrintTrader
