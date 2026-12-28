#pragma once

#include "core/foc/model/ThreePhaseMotorModel.hpp"

namespace foc
{
    // Per-phase values, B is assumed. Sources and derivation: documentation/theory/foc-plant-models.md.
    struct BLY172S_24V_4000
    {
        static inline const foc::Volts ratedSupply{ 24.0f };

        static inline const ThreePhaseMotorModel::Parameters parameters{
            .R = foc::Ohm{ 0.405f },
            .Ld = foc::Henry{ 0.00064f },
            .Lq = foc::Henry{ 0.00064f },
            .psi_f = foc::Weber{ 0.00544f },
            .p = 4,
            .J = foc::KilogramMeterSquared{ 0.0000048f },
            .B = foc::NewtonMeterSecondPerRadian{ 0.00001f },
            .maxSupportedCurrent = foc::Ampere{ 10.0f },
        };
    };
}
