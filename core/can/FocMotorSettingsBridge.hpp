#pragma once

#include "can-lite/categories/firmware_upgrade/FirmwareUpgradeControl.hpp"
#include "core/platform_abstraction/PlatformDiagnostics.hpp"
#include "core/state_machine/ControlModeStateMachine.hpp"
#include "e-foc-protocol/server/FocMotorCategoryServer.hpp"
#include "infra/util/Function.hpp"
#include <cstdint>
#include <functional>
#include <optional>

namespace can
{
    class FocMotorSettingsBridge
    {
    public:
        using FirmwareUpgrade = std::optional<std::reference_wrapper<services::FirmwareUpgradeControl>>;

        FocMotorSettingsBridge(FocMotorCategoryServer& server, state_machine::ControlModeStateMachine& controlMode,
            application::PlatformDiagnostics& diagnostics, FocResetCause resetCause, FocFirmwareIdentity firmware,
            FirmwareUpgrade firmwareUpgrade = std::nullopt);

        void SelectAlgorithm(FocControlLoop loop, uint8_t algorithm, const infra::Function<void(const FocAlgorithms&)>& onDone);
        void SetParameter(FocParameter parameter, float value, const infra::Function<void(FocParameterValue)>& onDone);
        FocAlgorithms ActiveAlgorithms() const;
        void QueryParameter(FocParameter parameter, const infra::Function<void(FocParameterValue)>& onDone);
        void ClearDiagnostics();
        void Recalibrate(const infra::Function<void()>& onAccepted);
        void ResetModel(const infra::Function<void(bool stored)>& onDone);
        void ReportTargetReached(const infra::Function<bool()>& isReached);
        void ServeInterlock(drivers::InterlockInputs& inputs);

    private:
        bool SettingOutstanding() const;
        void SetLoopSetting(FocParameter parameter, float value, const state_machine::ControlModeStateMachine::OnSetting& completed);
        void SetStoredSetting(FocParameter parameter, float value);
        void SetInterlockSetting(FocParameter parameter, bool used);
        void CompleteAlgorithmSelection(state_machine::SettingResult result);
        void CompleteParameter(state_machine::SettingResult result);
        void ReportSettingFailure(uint8_t commandId, state_machine::SettingResult result);
        void CompleteStagedVersionQuery(services::FirmwareVersion staged);
        FocParameterValue HeldValue(FocParameter parameter) const;
        FocParameterValue HeldLoopSetting(FocParameter parameter) const;
        FocParameterValue HeldMotorParameter(FocParameter parameter) const;
        FocParameterValue HeldCalibrationReading(FocParameter parameter) const;
        FocParameterValue HeldOnlineEstimate(FocParameter parameter) const;
        FocParameterValue HeldLoopStatistic(FocParameter parameter) const;
        FocParameterValue HeldPlatformReading(FocParameter parameter) const;
        FocParameterValue HeldMotionReading(FocParameter parameter) const;
        FocParameterValue HeldWindingTemperature() const;
        FocParameterValue HeldInterlockState(FocParameter parameter) const;
        FocParameterValue HeldRecalibrationReading(FocParameter parameter) const;

        FocMotorCategoryServer& server;
        state_machine::ControlModeStateMachine& controlMode;
        application::PlatformDiagnostics& diagnostics;
        FocResetCause resetCause;
        FocFirmwareIdentity firmware;
        FirmwareUpgrade firmwareUpgrade;
        infra::Function<bool()> targetReached;
        drivers::InterlockInputs* interlock{ nullptr };

        infra::Function<void(const FocAlgorithms&)> pendingAlgorithmCallback;
        infra::Function<void(FocParameterValue)> pendingParameterCallback;
        FocParameter pendingParameter{ FocParameter::currentBandwidth };
        infra::Function<void(FocParameterValue)> pendingStagedVersionCallback;
        FocParameter pendingStagedVersionParameter{ FocParameter::stagedVersionMajor };
        float previousStoredSetting{ 0.0f };
    };
}
