#include "core/supervision/InterlockMonitor.hpp"
#include <variant>

namespace supervision
{
    InterlockMonitor::InterlockMonitor(const infra::Function<void()>& onStop, const infra::Function<void(state_machine::FaultCode)>& onFault)
        : onStop{ onStop }
        , onFault{ onFault }
    {}

    void InterlockMonitor::Attach(const infra::Function<const state_machine::FocStateMachineBase&()>& activeDrive)
    {
        this->activeDrive = activeDrive;
    }

    void InterlockMonitor::Enable(drivers::InterlockInputs& inputs)
    {
        this->inputs = &inputs;
        inputs.OnEnableLost([this]()
            {
                if (activeDrive != nullptr && IsActive())
                    StopOrFault();
            });
        evaluationTimer.Start(evaluationPeriod, [this]()
            {
                Evaluate();
            });
    }

    void InterlockMonitor::Evaluate()
    {
        if (activeDrive == nullptr)
            return;

        if (!IsActive())
        {
            faultReported = false;
            lowEvaluations = 0;
            return;
        }

        if (!AnyLow())
        {
            lowEvaluations = 0;
            return;
        }

        if (++lowEvaluations < evaluationsToAct)
            return;

        lowEvaluations = 0;
        StopOrFault();
    }

    void InterlockMonitor::StopOrFault()
    {
        if (inputs->ExternalFaultInput() != drivers::InterlockInputState::low)
        {
            onStop();
            return;
        }

        if (faultReported)
            return;

        faultReported = true;
        onFault(state_machine::FaultCode::externalFault);
    }

    bool InterlockMonitor::AnyLow() const
    {
        return inputs->EnableInput() == drivers::InterlockInputState::low || inputs->ExternalFaultInput() == drivers::InterlockInputState::low;
    }

    bool InterlockMonitor::IsActive() const
    {
        const auto& drive = activeDrive();
        const auto& state = drive.CurrentState();

        return state_machine::IsOperating(state) || std::holds_alternative<state_machine::Calibrating>(state) || drive.IsPreparingEnable();
    }
}
