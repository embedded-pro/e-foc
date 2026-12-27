#pragma once

#include "hal_st/stm32fxxx/DigitalToAnalogPinStm.hpp"
#include "hal_st/stm32fxxx/PwmStm.hpp"
#include "hal_st/synchronous_stm32fxxx/SynchronousComparatorStm.hpp"
#include <optional>

namespace application
{
    class OverVoltageTrip
    {
    public:
        explicit OverVoltageTrip(hal::DacStm& dac);

        hal::PwmStmBase::BreakInput Break() const;

    private:
        static hal::ComparatorBaseStm::Config ComparatorConfig();

        hal::DigitalToAnalogPinImplStm threshold;
        // The bus-voltage sampling owns the input pin, which stays analog for both
        std::optional<hal::SynchronousComparatorStm> comparator;
    };
}
