#pragma once

#include "footprint/Analyzer.h"
#include "json.hpp"

// Port of UI/Rendering/FootprintRenderBuilder.cs. Returns the JSON the chart reads.
namespace footprint {
    nlohmann::json buildRender(const Snapshot &snapshot, double tickSize, double currentPrice,
                               const MarketProfile &market, Analyzer *analyzer = nullptr);
}
