#pragma once

#include "e-foc-protocol/foc/Units.hpp"
#include <optional>

namespace application
{
    // A thermistor to ground under a pull-up resistor to the converter's reference
    struct NtcDivider
    {
        float pullUpOhm;
        float resistanceAt25CelsiusOhm;
        float betaKelvin;
        foc::Celsius lowest;
        foc::Celsius highest;
    };

    // Empty when the reading, a fraction of the reference, is outside the divider's range: open or shorted.
    std::optional<foc::Celsius> NtcTemperature(float reading, const NtcDivider& divider);
}
