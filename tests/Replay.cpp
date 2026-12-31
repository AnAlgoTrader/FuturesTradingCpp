// Replays a tick file through the C++ footprint logic.
//   Q <time> <bid> <ask> | T <time> <price> <size> <unreported> | S <currentPrice>
// Replay <ticks> <window_ms>            prints one JSON line per S record
// Replay <ticks> <window_ms> <expected> compares against that output instead
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

#include "footprint/RenderBuilder.h"

namespace {
    // Exact, except that numbers may differ in the last bits: C# converts decimal
    // ratios (the bar widths) to double with slightly different rounding.
    bool same(const nlohmann::json &a, const nlohmann::json &b) {
        if (a.is_number() && b.is_number()) {
            const double x = a.get<double>(), y = b.get<double>();
            return std::abs(x - y) <= 1e-12 * std::max({1.0, std::abs(x), std::abs(y)});
        }
        if (a.type() != b.type() || a.size() != b.size()) return false;
        if (a.is_object()) {
            for (const auto &[key, value]: a.items())
                if (!b.contains(key) || !same(value, b.at(key))) return false;
            return true;
        }
        if (a.is_array()) return std::equal(a.begin(), a.end(), b.begin(), same);
        return a == b;
    }
}

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    std::ifstream ticks(argv[1]);
    std::ifstream expected;
    if (argc > 3) expected.open(argv[3]);
    if (!ticks || (argc > 3 && !expected)) return 2;

    const auto market = footprint::esMes();
    footprint::Classifier classifier(market.tickSize, market.barIntervalSeconds, 200, true,
                                     std::chrono::milliseconds(std::stoll(argv[2])));
    footprint::Analyzer analyzer;

    std::string kind;
    int snapshots = 0;
    while (ticks >> kind) {
        if (kind == "Q") {
            long long time;
            double bid, ask;
            ticks >> time >> bid >> ask;
            classifier.onQuote(time, bid, ask);
        } else if (kind == "T") {
            long long time;
            double price, size;
            int unreported;
            ticks >> time >> price >> size >> unreported;
            classifier.onTrade(time, price, footprint::toQuantity(size), unreported != 0);
        } else {
            double price;
            ticks >> price;
            auto render = footprint::buildRender(classifier.snapshot(), market.tickSize, price, market, &analyzer);
            const auto s = classifier.stats();
            render["stats"] = {s.aggressor, s.prevQuote, s.midRule, s.tickRule, s.carry,
                               s.unreported, s.rejectedQuotes, s.rejectedTrades};
            ++snapshots;
            if (!expected.is_open()) {
                std::cout << render.dump() << '\n';
                continue;
            }
            std::string line;
            if (!std::getline(expected, line) || !same(nlohmann::json::parse(line), render)) {
                std::fprintf(stderr, "Snapshot %d differs from the C# output\n", snapshots);
                return 1;
            }
        }
    }
    return snapshots > 0 ? 0 : 1;
}
