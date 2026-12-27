#pragma once

#include "core/services/leds/LedStatusSource.hpp"
#include "services/peripheral/LedPattern.hpp"
#include <cstdint>

namespace services
{
    struct LedPatterns
    {
        LedPattern green;
        LedPattern amber;
        LedPattern red;
    };

    enum class AmberLed : uint8_t
    {
        fitted,
        absent
    };

    LedPatterns PatternsFor(const LedStatus& status, AmberLed amberLed = AmberLed::fitted);
}
