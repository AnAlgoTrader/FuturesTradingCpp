#pragma once

#include <string>

// Port of Configuration/{MarketProfile,SignalSettings,MarketPresets}.cs
namespace footprint {
    struct SignalSettings {
        int breakoutLookback = 10;
        int trendLookbackBars = 8;
        double trendEfficiencyMin = 0.50;
        double trendConsistencyMin = 0.60;
        double trendRangeMultiple = 1.0;
        double trendCloseLocationMin = 0.60;
        int speedMedianWindow = 20;
        int speedMinBars = 8;
        int repeatControlBars = 3;
        double deltaFloorRatio = 2.0;
        double absorptionWickRatio = 0.20;
        double extremeVolumeRatio = 0.001;
        double imbalanceRatio = 3.0;
        double exhaustionVolumeRatio = 1.2;
        double exhaustionRangeRatio = 0.8;
        double breakoutMinVolumeRatio = 0.8;
        int fadeWindowBars = 3;
    };

    struct MarketProfile {
        std::string displayName;
        std::string dataSymbol;
        std::string tradeSymbol;
        std::string securityType = "FUT";
        std::string currency = "USD";
        std::string exchange;
        std::string currencySign = "$";
        double dataMultiplier = 0;
        double tradeMultiplier = 0;
        double tickSize = 0;
        int priceDecimals = 0;
        int barIntervalSeconds = 30;
        int divergenceWindowBars = 0;
        double divergenceMinCvdGapRatio = 0;
        SignalSettings signals{};
        double orderQuantity = 0;
        double commissionPerSide = 0;
    };

    inline MarketProfile esMes() {
        return {
            .displayName = "E-mini S&P 500 / Micro E-mini S&P 500",
            .dataSymbol = "ES",
            .tradeSymbol = "MES",
            .exchange = "CME",
            .dataMultiplier = 50,
            .tradeMultiplier = 5,
            .tickSize = 0.25,
            .priceDecimals = 2,
            .barIntervalSeconds = 30,
            .divergenceWindowBars = 20,
            .divergenceMinCvdGapRatio = 0.10,
            .orderQuantity = 1,
            .commissionPerSide = 0.7,
        };
    }
}
