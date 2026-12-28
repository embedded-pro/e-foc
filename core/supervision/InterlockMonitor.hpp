#pragma once

#include "core/platform_abstraction/interfaces/Drivers.hpp"
#include "core/state_machine/FaultNotifier.hpp"
#include "core/state_machine/FocStateMachine.hpp"
#include "infra/timer/Timer.hpp"
#include "infra/util/Function.hpp"
#include <chrono>
#include <cstdint>

namespace supervision
{
    // Also covers the phases of a calibration and of an enable in which the power stage is off, which the control interrupt does not
    class InterlockMonitor
    {
    public:
        static constexpr infra::Duration evaluationPeriod{ std::chrono::milliseconds(1) };
        static constexpr uint8_t evaluationsToAct{ 2 };

        InterlockMonitor(const infra::Function<void()>& onStop, const infra::Function<void(state_machine::FaultCode)>& onFault);

        void Attach(const infra::Function<const state_machine::FocStateMachineBase&()>& activeDrive);
        void Enable(drivers::InterlockInputs& inputs);

    private:
        void Evaluate();
        void StopOrFault();
        bool IsActive() const;
        bool AnyLow() const;

        infra::Function<void()> onStop;
        infra::Function<void(state_machine::FaultCode)> onFault;
        infra::Function<const state_machine::FocStateMachineBase&()> activeDrive;
        drivers::InterlockInputs* inputs{ nullptr };
        infra::TimerRepeating evaluationTimer;
        uint8_t lowEvaluations{ 0 };
        bool faultReported{ false };
    };
}
