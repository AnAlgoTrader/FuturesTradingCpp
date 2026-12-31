#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "footprint/Classifier.h"
#include "footprint/MarketProfile.h"

// Port of Domain/Footprint/FootprintSignalDetector.cs
namespace footprint {
    struct Signal {
        std::string acronym;
        std::string tone; // "bullish" or "bearish"
    };

    // Pure function of the completed bars. The result is keyed by bar id.
    std::map<std::int64_t, std::vector<Signal>> detectSignals(const std::vector<Bar> &completed, double tickSize,
                                                              const SignalSettings &settings);
}
