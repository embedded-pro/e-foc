#pragma once

#include "core/foc/model/ThreePhaseMotorModel.hpp"

namespace foc
{
    // Per-phase values, B is assumed. Sources and derivation: documentation/theory/foc-plant-models.md.
    struct M_2310P_LN_04K
    {
        static inline const foc::Volts ratedSupply{ 40.0f };

        static inline const ThreePhaseMotorModel::Parameters parameters{
            .R = foc::Ohm{ 0.36f },
            .Ld = foc::Henry{ 0.0002f },
            .Lq = foc::Henry{ 0.0002f },
            .psi_f = foc::Weber{ 0.0064f },
            .p = 4,
            .J = foc::KilogramMeterSquared{ 0.00000706f },
            .B = foc::NewtonMeterSecondPerRadian{ 0.000015f },
            .maxSupportedCurrent = foc::Ampere{ 20.0f },
        };
    };
}
