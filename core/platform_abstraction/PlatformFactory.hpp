#pragma once

#include "can-lite/categories/firmware_upgrade/FirmwareStaging.hpp"
#include "can-lite/core/MonitoredCan.hpp"
#include "core/foc/interfaces/Execution.hpp"
#include "core/platform_abstraction/PlatformDiagnostics.hpp"
#include "core/platform_abstraction/interfaces/Drivers.hpp"
#include "hal/interfaces/Eeprom.hpp"
#include "hal/interfaces/Gpio.hpp"
#include "infra/stream/OutputStream.hpp"
#include "infra/util/BoundedString.hpp"
#include "services/tracer/Tracer.hpp"
#include "services/util/Terminal.hpp"
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>

namespace application
{
    enum class ResetCause : uint8_t
    {
        powerUp = 0,
        brownOut = 1,
        software = 2,
        hardware = 3,
        watchdog = 4,
    };

    infra::TextOutputStream& operator<<(infra::TextOutputStream& stream, ResetCause cause);

    enum class BoardKind : uint8_t
    {
        unknown = 0,
        ekTm4c1294xl = 1,
        nucleoG474re = 2,
        nucleoH563zi = 3,
        emulated = 5,
        virtualBoard = 6,
        eFocG474 = 7,
    };

    class PlatformFactory
        : public drivers::ThreePhasePowerStage
        , public drivers::Encoder
    {
    protected:
        ~PlatformFactory() = default;

    public:
        enum class SampleAndHold
        {
            shortest,
            shorter,
            medium,
            longer,
            longest,
        };

        enum class BoardProtectionReason : uint8_t
        {
            overCurrent,
            overVoltage,
            underVoltage,
            overTemperature,
            externalFault,
        };

        enum class BoardProtectionState : uint8_t
        {
            clear,
            asserted,
            unknown,
        };

        struct PowerStageThermometer
        {
            drivers::Thermometer& thermometer;
            foc::Celsius deratingStart;
            foc::Celsius limit;
        };

        virtual void ConfigureAdcAndPwm(hal::Hertz baseFrequency, std::chrono::nanoseconds deadTime, SampleAndHold sampleAndHold) = 0;

        virtual drivers::DeadTimeLoss InverterDeadTimeLoss([[maybe_unused]] std::chrono::nanoseconds deadTime) const
        {
            return {};
        }

        virtual uint32_t DutyUpdateDelayPeriods() const
        {
            return 0;
        }

        virtual void SetEncoderResolution(uint32_t resolution) = 0;
        virtual void ConfigureCanBus(uint32_t bitRate, bool testMode) = 0;
        virtual services::MonitoredCan& CanBus() = 0;

        virtual void Run() = 0;
        virtual services::Tracer& Tracer() = 0;
        virtual services::TerminalWithCommands& Terminal() = 0;
        virtual hal::GpioPin& OperationalLed() = 0;
        virtual hal::GpioPin& WarningLed() = 0;
        virtual hal::GpioPin& FailureLed() = 0;
        virtual uint8_t BoardId() const = 0;
        virtual BoardKind GetBoardKind() const = 0;
        virtual hal::Hertz SystemClock() const = 0;
        virtual foc::Volts PowerSupplyVoltage() = 0;
        virtual foc::LowPriorityInterrupt& LowPriorityInterrupt() = 0;
        virtual hal::Eeprom& Eeprom() = 0;

        virtual void RegisterBoardProtection(const infra::Function<void(BoardProtectionReason)>& onProtection) = 0;
        virtual BoardProtectionState BoardProtectionStatus() = 0;

        virtual PlatformDiagnostics& Diagnostics() = 0;

        virtual void Reset() = 0;
        virtual ResetCause GetResetCause() const = 0;
        virtual infra::BoundedConstString FaultStatus() const = 0;

        virtual std::optional<services::FirmwareStaging> Staging()
        {
            return std::nullopt;
        }

        virtual bool HasWarningLed() const
        {
            return true;
        }

        virtual std::optional<PowerStageThermometer> PowerStageTemperature()
        {
            return std::nullopt;
        }

        virtual std::optional<std::reference_wrapper<drivers::InterlockInputs>> Interlock()
        {
            return std::nullopt;
        }

        virtual std::optional<std::reference_wrapper<drivers::EncoderIndex>> EncoderIndexChannel()
        {
            return std::nullopt;
        }
    };
}
