#pragma once

#include "core/foc/interfaces/Foc.hpp"
#include "core/services/non_volatile_memory/CalibrationData.hpp"
#include "core/state_machine/FaultNotifier.hpp"
#include "e-foc-protocol/foc/Units.hpp"
#include "infra/util/Function.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

namespace state_machine
{
    enum class CalibrationStep : uint8_t
    {
        currentOffsets,
        polePairs,
        resistanceAndInductance,
        alignment,
        frictionAndInertia,
        coggingMap,
        fluxLinkage
    };

    struct Idle
    {
        static constexpr const char* name{ "Idle" };
    };

    struct MechanicalRun
    {
        float inertia{ 0.0f };
        float friction{ 0.0f };
    };

    struct Calibrating
    {
        static constexpr std::size_t maxMechanicalRuns{ 3 };

        static constexpr const char* name{ "Calibrating" };

        CalibrationStep step{ CalibrationStep::polePairs };
        services::CalibrationData pendingData{};
        bool alignmentOnly{ false };
        uint8_t mechanicalAttempts{ 0 };
        std::array<MechanicalRun, maxMechanicalRuns> mechanicalRuns{};
        uint8_t mechanicalRunCount{ 0 };
        bool externalReservation{ false };
    };

    struct Ready
    {
        static constexpr const char* name{ "Ready" };

        services::CalibrationData loadedData{};
        bool rotorReferenceValid{ false };
        bool homed{ false };
    };

    struct Enabled
    {
        static constexpr const char* name{ "Enabled" };
    };

    struct Stopping
    {
        static constexpr const char* name{ "Stopping" };
    };

    struct Fault
    {
        static constexpr const char* name{ "Fault" };

        FaultCode code{ FaultCode::hardwareFault };
    };

    using State = std::variant<Idle, Calibrating, Ready, Enabled, Stopping, Fault>;

    inline bool IsOperating(const State& state)
    {
        return std::holds_alternative<Enabled>(state) || std::holds_alternative<Stopping>(state);
    }

    enum class CommandResult : uint8_t
    {
        ok,
        rejected,
        calibrationFailed,
        nvmFailed,
        abortedByFault,
        faultConditionActive,
        queued
    };

    inline bool IsStopped(const State& state)
    {
        return std::holds_alternative<Idle>(state) || std::holds_alternative<Ready>(state);
    }

    struct OnlineEstimates
    {
        foc::Ohm resistance;
        foc::MilliHenry inductance;
        foc::NewtonMeterSecondSquared inertia;
        foc::NewtonMeterSecondPerRadian viscousFriction;
        bool electricalSettled{ false };
        bool mechanicalSettled{ false };
    };

    class FocStateMachineBase
    {
    protected:
        ~FocStateMachineBase() = default;

    public:
        virtual const State& CurrentState() const = 0;
        virtual FaultCode LastFaultCode() const = 0;

        virtual bool HasPendingAsyncWork() const = 0;

        virtual bool IsPreparingEnable() const
        {
            return false;
        }

        virtual bool HasPartialCalibration() const = 0;

        virtual void CmdCalibrate(const infra::Function<void(CommandResult)>& onDone) = 0;
        virtual CommandResult CmdEnable() = 0;

        virtual void CmdEnableAsync(const infra::Function<void(CommandResult)>& onDone)
        {
            onDone(CmdEnable());
        }

        virtual CommandResult CmdDisable() = 0;
        virtual CommandResult CmdClearFault() = 0;
        virtual void CmdClearCalibration(const infra::Function<void(CommandResult)>& onDone) = 0;
        virtual CommandResult CmdEmergencyStop() = 0;
        virtual CommandResult CmdQuickStop() = 0;

        virtual std::optional<OnlineEstimates> CurrentOnlineEstimates()
        {
            return std::nullopt;
        }

        virtual foc::MotionObservation ObserveMotion() const
        {
            return {};
        }

        foc::RadiansPerSecond MeasuredSpeed() const
        {
            return ObserveMotion().measuredSpeed;
        }
    };
}
