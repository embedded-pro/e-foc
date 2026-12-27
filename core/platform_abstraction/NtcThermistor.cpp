#include "core/platform_abstraction/NtcThermistor.hpp"
#include "numerical/math/Math.hpp"

namespace application
{
    namespace
    {
        constexpr float zeroCelsiusKelvin{ 273.15f };
        constexpr float referenceKelvin{ zeroCelsiusKelvin + 25.0f };
    }

    std::optional<foc::Celsius> NtcTemperature(float reading, const NtcDivider& divider)
    {
        if (reading <= 0.0f || reading >= 1.0f)
            return std::nullopt;

        const auto resistance = divider.pullUpOhm * reading / (1.0f - reading);
        const auto inverseKelvin = 1.0f / referenceKelvin + math::Log(resistance / divider.resistanceAt25CelsiusOhm) / divider.betaKelvin;
        const auto celsius = 1.0f / inverseKelvin - zeroCelsiusKelvin;

        if (inverseKelvin <= 0.0f || celsius < divider.lowest.Value() || celsius > divider.highest.Value())
            return std::nullopt;

        return foc::Celsius{ celsius };
    }
}
