#pragma once

#include "core/foc/interfaces/Foc.hpp"
#include <gmock/gmock.h>

namespace foc
{
    class FocTorqueMock
        : public FocTorque
    {
    public:
        MOCK_METHOD(bool, Configure, (const MotorModelParameters& parameters), (override));
        MOCK_METHOD(void, Enable, (), (override));
        MOCK_METHOD(void, Disable, (), (override));
        MOCK_METHOD(void, SetPoint, (IdAndIqPoint), (override));
        MOCK_METHOD(SelectResult, SetCurrentTunings, (const CurrentLoopTunings& tunings), (override));
        MOCK_METHOD(SelectResult, SelectCurrentAlgorithm, (CurrentAlgorithm algorithm), (override));
        MOCK_METHOD(CurrentAlgorithm, ActiveCurrentAlgorithm, (), (const, override));
        MOCK_METHOD(MotionObservation, ObserveMotion, (), (const, override));
        MOCK_METHOD(PhasePwmDutyCycles, Calculate, (const PhaseCurrents& currentPhases, Radians& position), (override));
        MOCK_METHOD(Ampere, MeasuredQuadratureCurrent, (), (const, override));
    };

    class SpeedLoopTunableMock
        : public SpeedLoopTunable
    {
    public:
        MOCK_METHOD(bool, ConfigureMechanics, (const MechanicalModelParameters& parameters), (override));
        MOCK_METHOD(SelectResult, SetSpeedTunings, (const SpeedLoopTunings& tunings), (override));
    };

    class FocSpeedMock
        : public FocSpeed
    {
    public:
        MOCK_METHOD(bool, Configure, (const MotorModelParameters& parameters), (override));
        MOCK_METHOD(bool, ConfigureMechanics, (const MechanicalModelParameters& parameters), (override));
        MOCK_METHOD(void, Enable, (), (override));
        MOCK_METHOD(void, Disable, (), (override));
        MOCK_METHOD(void, SetPoint, (RadiansPerSecond), (override));
        MOCK_METHOD(SelectResult, SetCurrentTunings, (const CurrentLoopTunings& tunings), (override));
        MOCK_METHOD(SelectResult, SetSpeedTunings, (const SpeedLoopTunings& tunings), (override));
        MOCK_METHOD(SelectResult, SelectCurrentAlgorithm, (CurrentAlgorithm algorithm), (override));
        MOCK_METHOD(CurrentAlgorithm, ActiveCurrentAlgorithm, (), (const, override));
        MOCK_METHOD(SelectResult, SelectSpeedAlgorithm, (SpeedAlgorithm algorithm), (override));
        MOCK_METHOD(SpeedAlgorithm, ActiveSpeedAlgorithm, (), (const, override));
        MOCK_METHOD(void, SetOnlineMechanicalEstimator, (OnlineMechanicalEstimator & estimator), (override));
        MOCK_METHOD(void, SetOnlineElectricalEstimator, (OnlineElectricalEstimator & estimator), (override));
        MOCK_METHOD(hal::Hertz, OuterLoopFrequency, (), (const, override));
        MOCK_METHOD(MotionObservation, ObserveMotion, (), (const, override));
        MOCK_METHOD(PhasePwmDutyCycles, Calculate, (const PhaseCurrents& currentPhases, Radians& position), (override));
        MOCK_METHOD(Ampere, MeasuredQuadratureCurrent, (), (const, override));
    };

    class SpeedCommandableMock
        : public SpeedCommandable
    {
    public:
        MOCK_METHOD(void, EnableSpeedCommand, (), (override));
        MOCK_METHOD(void, DisableSpeedCommand, (), (override));
        MOCK_METHOD(void, CommandSpeed, (RadiansPerSecond speed), (override));
        MOCK_METHOD(hal::Hertz, SpeedCommandFrequency, (), (const, override));
    };

    class CurrentCommandableMock
        : public CurrentCommandable
    {
    public:
        MOCK_METHOD(void, EnableCurrentCommand, (), (override));
        MOCK_METHOD(void, DisableCurrentCommand, (), (override));
        MOCK_METHOD(void, CommandCurrent, (Ampere quadrature), (override));
        MOCK_METHOD(Volts, QuadratureVoltage, (), (const, override));
    };

    class FocPositionMock
        : public FocPosition
    {
    public:
        MOCK_METHOD(bool, Configure, (const MotorModelParameters& parameters), (override));
        MOCK_METHOD(bool, ConfigureMechanics, (const MechanicalModelParameters& parameters), (override));
        MOCK_METHOD(void, Enable, (), (override));
        MOCK_METHOD(void, Disable, (), (override));
        MOCK_METHOD(void, SetPoint, (Radians), (override));
        MOCK_METHOD(SelectResult, SetCurrentTunings, (const CurrentLoopTunings& tunings), (override));
        MOCK_METHOD(SelectResult, SetSpeedTunings, (const SpeedLoopTunings& tunings), (override));
        MOCK_METHOD(SelectResult, SetPositionTunings, (const PositionLoopTunings& tunings), (override));
        MOCK_METHOD(SelectResult, SelectCurrentAlgorithm, (CurrentAlgorithm algorithm), (override));
        MOCK_METHOD(CurrentAlgorithm, ActiveCurrentAlgorithm, (), (const, override));
        MOCK_METHOD(SelectResult, SelectSpeedAlgorithm, (SpeedAlgorithm algorithm), (override));
        MOCK_METHOD(SpeedAlgorithm, ActiveSpeedAlgorithm, (), (const, override));
        MOCK_METHOD(SelectResult, SelectPositionAlgorithm, (PositionAlgorithm algorithm), (override));
        MOCK_METHOD(PositionAlgorithm, ActivePositionAlgorithm, (), (const, override));
        MOCK_METHOD(void, SetOnlineMechanicalEstimator, (OnlineMechanicalEstimator & estimator), (override));
        MOCK_METHOD(void, SetOnlineElectricalEstimator, (OnlineElectricalEstimator & estimator), (override));
        MOCK_METHOD(MotionObservation, ObserveMotion, (), (const, override));
        MOCK_METHOD(PhasePwmDutyCycles, Calculate, (const PhaseCurrents& currentPhases, Radians& position), (override));
        MOCK_METHOD(Ampere, MeasuredQuadratureCurrent, (), (const, override));
    };
}
