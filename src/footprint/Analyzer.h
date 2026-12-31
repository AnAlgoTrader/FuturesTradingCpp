#pragma once

#include <cstdint>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "footprint/Classifier.h"
#include "footprint/MarketProfile.h"

// Port of Domain/Footprint/FootprintAnalyzer.cs
namespace footprint {
    struct OrderFlowContext {
        double pocPrice = 0;
        double currentDelta = 0;
        double deltaPercent = 0;
        Quantity currentVolume = 0;
        std::string pocPosition = "-";
        std::string pocMigration = "-";
        double cumulativeDelta = 0;
        std::string deltaDivergence = "None";
    };

    // Keeps session state (cumulative delta), so use one instance per session.
    class Analyzer {
    public:
        OrderFlowContext analyze(const Snapshot &snapshot, double tickSize, const MarketProfile &market);

    private:
        struct Point {
            double high, low;
            Quantity cvd, delta;
        };

        void computeDivergence(double tickSize, const MarketProfile &market);

        std::mutex mutex_;
        std::set<std::int64_t> processed_;
        OrderFlowContext last_;
        Quantity sessionDelta_ = 0;
        std::vector<Point> window_;
        std::string divergence_ = "None";
    };
}
