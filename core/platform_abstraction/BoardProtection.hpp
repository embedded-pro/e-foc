#pragma once

#include "core/platform_abstraction/PlatformFactory.hpp"
#include "e-foc-protocol/foc/Units.hpp"
#include "numerical/math/CompilerOptimizations.hpp"
#include "numerical/math/Math.hpp"
#include <cmath>

namespace application
{
    struct BoardProtectionLimits
    {
        foc::Volts overVoltage;
        foc::Volts underVoltage;
    };

    ALWAYS_INLINE_HOT bool ExceedsOverCurrent(foc::Ampere a, foc::Ampere b, foc::Ampere c, foc::Ampere limit)
    {
        const auto bound = limit.Value();
        return math::Abs(a.Value()) > bound || math::Abs(b.Value()) > bound || math::Abs(c.Value()) > bound;
    }

    // Over-current and the gate supply share a latch; an over-current is gone once the gates are off.
    constexpr PlatformFactory::BoardProtectionReason HardwareTripReason(bool overVoltageLatched, bool gateSupplyFault)
    {
        if (overVoltageLatched)
            return PlatformFactory::BoardProtectionReason::overVoltage;

        return gateSupplyFault ? PlatformFactory::BoardProtectionReason::underVoltage : PlatformFactory::BoardProtectionReason::overCurrent;
    }

    // Event-loop context only: readBusVoltage may block, and it is skipped while a latch already decides the answer.
    template<typename ReadBusVoltage>
    PlatformFactory::BoardProtectionState EvaluateBoardProtection(bool overCurrentLatched, bool pwmFaultLatched, const BoardProtectionLimits& limits, ReadBusVoltage&& readBusVoltage)
    {
        if (overCurrentLatched || pwmFaultLatched)
            return PlatformFactory::BoardProtectionState::asserted;

        const auto bus = readBusVoltage().Value();
        const auto inRange = bus >= limits.underVoltage.Value() && bus <= limits.overVoltage.Value();

        return inRange ? PlatformFactory::BoardProtectionState::clear : PlatformFactory::BoardProtectionState::asserted;
    }
}
