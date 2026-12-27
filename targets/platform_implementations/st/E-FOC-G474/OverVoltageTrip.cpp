#include "targets/platform_implementations/st/E-FOC-G474/OverVoltageTrip.hpp"
#include HARDWARE_PINS_AND_PERIPHERALS_HEADER
#include <array>

namespace application
{
    namespace
    {
        // Comparator 4 shares its input pin with the bus-voltage conversion; DAC 3 channel 2 is its internal threshold
        constexpr uint8_t comparatorIndex{ 4 };
        // 20 mV is 0.4 V on the bus
        constexpr uint8_t hysteresisMillivolts{ 20 };

        constexpr std::array<hal::PwmStmBase::BreakSource, 1> breakSources{ { { hal::PwmStmBase::BreakSource::Peripheral::comparator, comparatorIndex } } };
    }

    OverVoltageTrip::OverVoltageTrip(hal::DacStm& dac)
        : threshold{ hal::DigitalToAnalogPinImplStm::Channel::channel2, dac, hal::DigitalToAnalogPinImplStm::internal }
    {
        threshold.Set(Peripheral::overvoltageThresholdCounts);
        comparator.emplace(comparatorIndex, hal::dummyPinStm, hal::dummyPinStm, hal::dummyPinStm, ComparatorConfig());
    }

    hal::PwmStmBase::BreakInput OverVoltageTrip::Break() const
    {
        hal::PwmStmBase::BreakInput input;
        input.filter = Peripheral::overcurrentBreakFilter;
        input.sources = infra::MakeRange(breakSources);
        return input;
    }

    hal::ComparatorBaseStm::Config OverVoltageTrip::ComparatorConfig()
    {
        hal::ComparatorBaseStm::Config config;
        config.inputPlus = hal::ComparatorBaseStm::Config::InputPlus::io1;
        config.inputMinus = hal::ComparatorBaseStm::Config::InputMinus::dacInternal;
        config.hysteresisMillivolts = hysteresisMillivolts;
        return config;
    }
}
