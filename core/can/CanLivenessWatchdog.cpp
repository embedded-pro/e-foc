#include "core/can/CanLivenessWatchdog.hpp"

namespace can
{
    CanLivenessWatchdog::CanLivenessWatchdog(services::CanProtocolServer& server, state_machine::ControlModeStateMachine& controlMode, services::Tracer& tracer)
        : services::CanProtocolServerObserver(server)
        , controlMode(controlMode)
        , tracer(tracer)
    {}

    void CanLivenessWatchdog::Online()
    {}

    void CanLivenessWatchdog::Offline()
    {
        auto& stateMachine = controlMode.Drive().ActiveStateMachine();
        const auto& state = stateMachine.CurrentState();

        if (std::holds_alternative<state_machine::Enabled>(state))
            tracer.Trace() << "[CAN] Client lost while enabled, stopping drive";
        else if (std::holds_alternative<state_machine::Calibrating>(state) && std::get<state_machine::Calibrating>(state).externalReservation)
            tracer.Trace() << "[CAN] Client lost during its identification, stopping drive";
        else
        {
            // A stopped drive accepts a disable only while it prepares to enable
            if (state_machine::IsStopped(state) && stateMachine.CmdDisable() == state_machine::CommandResult::ok)
                tracer.Trace() << "[CAN] Client lost while preparing to enable, start abandoned";
            return;
        }

        stateMachine.CmdEmergencyStop();
    }
}
