#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace footprint {
    // Stands in for C# decimal: a fixed-point size with 8 decimals, so sums and
    // ratio tests are exact. Plain double would round thresholds differently.
    using Quantity = std::int64_t;

    inline constexpr Quantity kOne = 100'000'000;

    inline Quantity toQuantity(double value) { return std::llround(value * kOne); }

    inline double toDouble(Quantity q) { return static_cast<double>(q) / kOne; }

    // value >= ratio * base, without rounding.
    inline bool atLeast(Quantity value, double ratio, Quantity base) {
        return static_cast<__int128>(value) * kOne >= static_cast<__int128>(toQuantity(ratio)) * base;
    }

    // ratio * base, truncated to 8 decimals.
    inline Quantity scale(double ratio, Quantity base) {
        return static_cast<Quantity>(static_cast<__int128>(toQuantity(ratio)) * base / kOne);
    }

    inline std::string toString(Quantity q) {
        const Quantity magnitude = std::llabs(q);
        std::string text = (q < 0 ? "-" : "") + std::to_string(magnitude / kOne);
        if (const Quantity fraction = magnitude % kOne) {
            std::string digits = std::to_string(fraction + kOne).substr(1);
            digits.erase(digits.find_last_not_of('0') + 1);
            text += "." + digits;
        }
        return text;
    }
}
