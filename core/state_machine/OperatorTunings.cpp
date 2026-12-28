#include "core/state_machine/OperatorTunings.hpp"
#include "e-foc-protocol/foc/CommandLimits.hpp"
#include "e-foc-protocol/foc/ParameterValidation.hpp"

namespace state_machine
{
    namespace
    {
        using foc::CommandLimits;

        bool IsAutomaticOr(bool acceptable, float bandwidth)
        {
            return bandwidth == 0.0f || acceptable;
        }

        bool IsAcceptableWeight(float weight)
        {
            return foc::IsWithinInclusive(weight, CommandLimits::minWeight, CommandLimits::maxWeight);
        }

        bool IsAcceptableReferenceTimeConstant(float timeConstant)
        {
            return foc::IsWithinInclusive(timeConstant, CommandLimits::minReferenceTimeConstant, CommandLimits::maxReferenceTimeConstant);
        }

        float WithinOrDefault(float value, float minimum, float maximum, float fallback)
        {
            return foc::IsWithinInclusive(value, minimum, maximum) ? value : fallback;
        }
    }

    foc::CurrentLoopTunings StoredCurrentTunings(const services::ConfigData& config)
    {
        const auto& stored = config.currentLoop;
        return foc::CurrentLoopTunings{ stored.bandwidth, stored.switchingGain, stored.boundaryLayer, config.currentTwoStepDeadbeat != 0 };
    }

    foc::SpeedLoopTunings StoredSpeedTunings(const services::ConfigData& config)
    {
        const auto& stored = config.speedLoop;
        return foc::SpeedLoopTunings{ stored.bandwidth, stored.errorWeight, stored.integralWeight, stored.observerBandwidthRatio, stored.referenceTimeConstant };
    }

    foc::PositionLoopTunings StoredPositionTunings(const services::ConfigData& config)
    {
        const auto& stored = config.positionLoop;
        return foc::PositionLoopTunings{ stored.bandwidth, stored.errorWeight, stored.speedErrorWeight, stored.integralWeight, stored.referenceTimeConstant };
    }

    void StoreTunings(services::ConfigData& config, const foc::CurrentLoopTunings& tunings)
    {
        config.currentLoop = services::CurrentLoopSettings{ tunings.bandwidth, tunings.switchingGain, tunings.boundaryLayer };
        config.currentTwoStepDeadbeat = tunings.twoStepDeadbeat ? 1 : 0;
    }

    void StoreTunings(services::ConfigData& config, const foc::SpeedLoopTunings& tunings)
    {
        config.speedLoop = services::SpeedLoopSettings{ tunings.bandwidth, tunings.speedErrorWeight, tunings.integralWeight, tunings.observerBandwidthRatio, tunings.referenceTimeConstant };
    }

    void StoreTunings(services::ConfigData& config, const foc::PositionLoopTunings& tunings)
    {
        config.positionLoop = services::PositionLoopSettings{ tunings.bandwidth, tunings.positionErrorWeight, tunings.speedErrorWeight, tunings.integralWeight, tunings.referenceTimeConstant };
    }

    bool IsAcceptable(const foc::CurrentLoopTunings& tunings)
    {
        return IsAutomaticOr(foc::IsAcceptableCurrentBandwidth(tunings.bandwidth), tunings.bandwidth) &&
               foc::IsWithinInclusive(tunings.switchingGain, 0.0f, CommandLimits::maxSwitchingGain) &&
               foc::IsWithinInclusive(tunings.boundaryLayer, CommandLimits::minBoundaryLayer, CommandLimits::maxBoundaryLayer);
    }

    bool IsAcceptable(const foc::SpeedLoopTunings& tunings)
    {
        return IsAutomaticOr(foc::IsAcceptableSpeedBandwidth(tunings.bandwidth), tunings.bandwidth) &&
               IsAcceptableWeight(tunings.speedErrorWeight) &&
               IsAcceptableWeight(tunings.integralWeight) &&
               foc::IsWithinInclusive(tunings.observerBandwidthRatio, CommandLimits::minObserverBandwidthRatio, CommandLimits::maxObserverBandwidthRatio) &&
               IsAcceptableReferenceTimeConstant(tunings.referenceTimeConstant);
    }

    bool IsAcceptable(const foc::PositionLoopTunings& tunings)
    {
        return IsAutomaticOr(foc::IsAcceptablePositionBandwidth(tunings.bandwidth), tunings.bandwidth) &&
               IsAcceptableWeight(tunings.positionErrorWeight) &&
               IsAcceptableWeight(tunings.speedErrorWeight) &&
               IsAcceptableWeight(tunings.integralWeight) &&
               IsAcceptableReferenceTimeConstant(tunings.referenceTimeConstant);
    }

    bool IsDesignable(const foc::CurrentLoopTunings& tunings)
    {
        return tunings.switchingGain < tunings.boundaryLayer;
    }

    void SanitizeTunings(services::ConfigData& config)
    {
        const auto defaults = services::ConfigData{};

        if (!IsAcceptable(StoredCurrentTunings(config)) || !IsDesignable(StoredCurrentTunings(config)))
            StoreTunings(config, StoredCurrentTunings(defaults));

        if (!IsAcceptable(StoredSpeedTunings(config)))
            StoreTunings(config, StoredSpeedTunings(defaults));

        if (!IsAcceptable(StoredPositionTunings(config)))
            StoreTunings(config, StoredPositionTunings(defaults));
    }

    void SanitizeSupervision(services::ConfigData& config)
    {
        constexpr services::SupervisionSettings defaults{};
        auto& stored = config.supervision;

        stored.window = WithinOrDefault(stored.window, CommandLimits::minSupervisionWindow, CommandLimits::maxSupervisionWindow, defaults.window);
        stored.currentFraction = WithinOrDefault(stored.currentFraction, CommandLimits::minSupervisionCurrentFraction, CommandLimits::maxSupervisionCurrentFraction, defaults.currentFraction);
        stored.demandedSpeed = WithinOrDefault(stored.demandedSpeed, CommandLimits::minSupervisionDemandedSpeed, CommandLimits::maxSupervisionDemandedSpeed, defaults.demandedSpeed);
        stored.positionError = WithinOrDefault(stored.positionError, CommandLimits::minSupervisionPositionError, CommandLimits::maxSupervisionPositionError, defaults.positionError);
        stored.stillExcursion = WithinOrDefault(stored.stillExcursion, CommandLimits::minSupervisionStillExcursion, CommandLimits::maxSupervisionStillExcursion, defaults.stillExcursion);

        if (config.stallDetection > 1)
            config.stallDetection = services::ConfigData{}.stallDetection;
        if (config.recalibrationMode > static_cast<uint8_t>(services::RecalibrationMode::automatic))
            config.recalibrationMode = services::ConfigData{}.recalibrationMode;
        if (config.homingRequired > 1)
            config.homingRequired = services::ConfigData{}.homingRequired;
        if (config.positionCircular > 1)
            config.positionCircular = services::ConfigData{}.positionCircular;
        if (config.enableInputUnused > 1)
            config.enableInputUnused = services::ConfigData{}.enableInputUnused;
        if (config.externalFaultInputUsed > 1)
            config.externalFaultInputUsed = services::ConfigData{}.externalFaultInputUsed;
    }

    void SanitizeLimits(services::ConfigData& config)
    {
        constexpr services::LimitSettings defaults{};
        auto& stored = config.limits;

        stored.overspeedLimit = WithinOrDefault(stored.overspeedLimit, CommandLimits::minOverspeedLimit, CommandLimits::maxOverspeedLimit, defaults.overspeedLimit);
        stored.followingErrorWindow = WithinOrDefault(stored.followingErrorWindow, 0.0f, CommandLimits::maxFollowingErrorWindow, defaults.followingErrorWindow);
        stored.followingErrorTime = WithinOrDefault(stored.followingErrorTime, CommandLimits::minFollowingErrorTime, CommandLimits::maxFollowingErrorTime, defaults.followingErrorTime);
        stored.speedAcceleration = WithinOrDefault(stored.speedAcceleration, 0.0f, CommandLimits::maxSpeedRate, defaults.speedAcceleration);
        stored.speedDeceleration = WithinOrDefault(stored.speedDeceleration, 0.0f, CommandLimits::maxSpeedRate, defaults.speedDeceleration);
        stored.profileVelocity = WithinOrDefault(stored.profileVelocity, 0.0f, CommandLimits::maxOverspeedLimit, defaults.profileVelocity);
        stored.profileAcceleration = WithinOrDefault(stored.profileAcceleration, 0.0f, CommandLimits::maxSpeedRate, defaults.profileAcceleration);
        stored.profileDeceleration = WithinOrDefault(stored.profileDeceleration, 0.0f, CommandLimits::maxSpeedRate, defaults.profileDeceleration);
        stored.profileJerk = WithinOrDefault(stored.profileJerk, 0.0f, CommandLimits::maxProfileJerk, defaults.profileJerk);
        stored.commandTimeout = WithinOrDefault(stored.commandTimeout, 0.0f, CommandLimits::maxCommandTimeout, defaults.commandTimeout);
        stored.continuousCurrent = WithinOrDefault(stored.continuousCurrent, 0.0f, CommandLimits::maxRatedCurrent, defaults.continuousCurrent);
        stored.peakCurrent = WithinOrDefault(stored.peakCurrent, 0.0f, CommandLimits::maxRatedCurrent, defaults.peakCurrent);
        stored.peakCurrentTime = WithinOrDefault(stored.peakCurrentTime, CommandLimits::minPeakCurrentTime, CommandLimits::maxPeakCurrentTime, defaults.peakCurrentTime);
        stored.positionWindow = WithinOrDefault(stored.positionWindow, 0.0f, CommandLimits::maxPositionWindow, defaults.positionWindow);
        stored.positionWindowTime = WithinOrDefault(stored.positionWindowTime, 0.0f, CommandLimits::maxPositionWindowTime, defaults.positionWindowTime);
        stored.positionMinimum = WithinOrDefault(stored.positionMinimum, -CommandLimits::maxPositionLimit, CommandLimits::maxPositionLimit, defaults.positionMinimum);
        stored.positionMaximum = WithinOrDefault(stored.positionMaximum, -CommandLimits::maxPositionLimit, CommandLimits::maxPositionLimit, defaults.positionMaximum);
        stored.calibrationTemperature = WithinOrDefault(stored.calibrationTemperature, CommandLimits::minCalibrationTemperature, CommandLimits::maxCalibrationTemperature, defaults.calibrationTemperature);
        stored.temperatureLimit = WithinOrDefault(stored.temperatureLimit, CommandLimits::minTemperatureLimit, CommandLimits::maxTemperatureLimit, defaults.temperatureLimit);
        stored.temperatureMargin = WithinOrDefault(stored.temperatureMargin, CommandLimits::minTemperatureMargin, CommandLimits::maxTemperatureMargin, defaults.temperatureMargin);
        stored.busVoltageMinimum = WithinOrDefault(stored.busVoltageMinimum, 0.0f, CommandLimits::maxBusVoltageLimit, defaults.busVoltageMinimum);
        stored.busVoltageMaximum = WithinOrDefault(stored.busVoltageMaximum, 0.0f, CommandLimits::maxBusVoltageLimit, defaults.busVoltageMaximum);
        stored.quickStopDeceleration = WithinOrDefault(stored.quickStopDeceleration, 0.0f, CommandLimits::maxSpeedRate, defaults.quickStopDeceleration);
    }
}
