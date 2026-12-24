#include "core/platform_abstraction/interfaces/test_doubles/DriversMock.hpp"
#include "core/services/alignment/MotorAlignmentImpl.hpp"
#include "infra/timer/test_helper/ClockFixture.hpp"
#include "infra/util/WithSharedAccess.hpp"
#include <array>
#include <cmath>
#include <gmock/gmock.h>
#include <numbers>
#include <optional>

namespace
{
    using namespace testing;

    bool WithinOneStep(hal::DutyCycle actual, hal::DutyCycle expected)
    {
        return (actual.Value() > expected.Value() ? actual.Value() - expected.Value() : expected.Value() - actual.Value()) <= 1;
    }

    MATCHER_P(PhasePwmDutyCyclesEq, expected, "")
    {
        return WithinOneStep(arg.a, expected.a) &&
               WithinOneStep(arg.b, expected.b) &&
               WithinOneStep(arg.c, expected.c);
    }

    class MotorAlignmentTest
        : public ::testing::Test
        , public infra::ClockFixture
    {
    public:
        void TearDown() override
        {
            ExecuteAllActions();
        }

        void TriggerSettledSamples(std::size_t count)
        {
            for (std::size_t i = 0; i < count; ++i)
                driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
        }

        StrictMock<drivers::ThreePhaseInverterMock> driverMock;
        StrictMock<drivers::EncoderMock> encoderMock;
        infra::WithSharedAccess<services::MotorAlignmentImpl> alignment{ driverMock, encoderMock };
    };
}

TEST_F(MotorAlignmentTest, ForceAlignment_ConfiguresCorrectPwmDutyCycles)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    std::size_t polePairs = 7;

    foc::PhasePwmDutyCycles expectedPwm{
        hal::DutyCycle::FromPercent(60),
        hal::DutyCycle::FromPercent(45),
        hal::DutyCycle::FromPercent(45)
    };

    EXPECT_CALL(encoderMock, Read()).Times(1);
    EXPECT_CALL(driverMock, Stop()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(PhasePwmDutyCyclesEq(expectedPwm))).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(hal::Hertz{ 1000 }, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    bool callbackCalled = false;
    alignment->ForceAlignment(polePairs, config, [&callbackCalled](std::optional<foc::Radians>)
        {
            callbackCalled = true;
        });

    EXPECT_FALSE(callbackCalled);
}

TEST_F(MotorAlignmentTest, ForceAlignment_ReturnsNulloptWhenTimeoutOccurs)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.maxSamples = 10;
    config.settledThreshold = foc::Radians{ 0.001f };
    config.settledCount = 5;
    std::size_t polePairs = 7;

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(polePairs, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    for (std::size_t i = 0; i < config.maxSamples - 1; ++i)
    {
        EXPECT_CALL(encoderMock, Read())
            .WillOnce(Return(foc::Radians{ static_cast<float>(i) * 0.1f }));
        driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    }

    driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    EXPECT_FALSE(result.has_value());
}

TEST_F(MotorAlignmentTest, ForceAlignment_ConvergesWhenPositionStable)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.maxSamples = 100;
    config.settledThreshold = foc::Radians{ 0.001f };
    config.settledCount = 5;
    std::size_t polePairs = 7;

    foc::Radians initialPosition{ 0.0f };
    foc::Radians stablePosition{ 1.5f };

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(initialPosition));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(encoderMock, SetZero()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(polePairs, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(foc::Radians{ 0.5f }))
        .WillOnce(Return(foc::Radians{ 1.0f }))
        .WillOnce(Return(foc::Radians{ 1.4f }))
        .WillRepeatedly(Return(stablePosition));

    for (std::size_t i = 0; i < 4 + config.settledCount; ++i)
        driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    ASSERT_TRUE(result.has_value());
    EXPECT_NEAR(result->Value(), stablePosition.Value(), 0.01f);
}

TEST_F(MotorAlignmentTest, ForceAlignment_CalculatesCorrectOffsetForDifferentPolePairs)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.settledThreshold = foc::Radians{ 0.001f };
    config.settledCount = 3;
    std::size_t polePairs = 4;

    foc::Radians mechanicalPosition{ 0.785f };

    EXPECT_CALL(encoderMock, Read())
        .Times(AtLeast(1))
        .WillRepeatedly(Return(mechanicalPosition));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(encoderMock, SetZero()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(polePairs, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    for (std::size_t i = 0; i < config.settledCount; ++i)
        driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    ASSERT_TRUE(result.has_value());
    EXPECT_NEAR(result->Value(), mechanicalPosition.Value(), 0.001f);
}

TEST_F(MotorAlignmentTest, ForceAlignment_ResetsCounterWhenPositionChanges)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.maxSamples = 100;
    config.settledThreshold = foc::Radians{ 0.001f };
    config.settledCount = 5;
    std::size_t polePairs = 7;

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(encoderMock, SetZero()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(polePairs, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    foc::Radians finalPosition{ 1.5f };

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(foc::Radians{ 1.0f }))
        .WillOnce(Return(foc::Radians{ 1.0f }))
        .WillOnce(Return(foc::Radians{ 1.0f }))
        .WillOnce(Return(foc::Radians{ 1.5f }))
        .WillRepeatedly(Return(finalPosition));

    for (std::size_t i = 0; i < 4 + config.settledCount; ++i)
        driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    ASSERT_TRUE(result.has_value());
}

TEST_F(MotorAlignmentTest, ForceAlignment_WithCustomVoltagePercent)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(30);
    std::size_t polePairs = 7;

    foc::PhasePwmDutyCycles expectedPwm{
        hal::DutyCycle::FromPercent(65),
        hal::DutyCycle{ hal::DutyCycle::fullScale * 425 / 1000 },
        hal::DutyCycle{ hal::DutyCycle::fullScale * 425 / 1000 }
    };

    EXPECT_CALL(encoderMock, Read()).Times(1);
    EXPECT_CALL(driverMock, Stop()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(PhasePwmDutyCyclesEq(expectedPwm))).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(hal::Hertz{ 1000 }, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    bool callbackCalled = false;
    alignment->ForceAlignment(polePairs, config, [&callbackCalled](std::optional<foc::Radians>)
        {
            callbackCalled = true;
        });

    EXPECT_FALSE(callbackCalled);
}

TEST_F(MotorAlignmentTest, ForceAlignment_WithCustomSamplingFrequency)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.samplingFrequency = hal::Hertz{ 2000 };
    std::size_t polePairs = 7;

    EXPECT_CALL(encoderMock, Read()).Times(1);
    EXPECT_CALL(driverMock, Stop()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(hal::Hertz{ 2000 }, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    bool callbackCalled = false;
    alignment->ForceAlignment(polePairs, config, [&callbackCalled](std::optional<foc::Radians>)
        {
            callbackCalled = true;
        });

    EXPECT_FALSE(callbackCalled);
}

TEST_F(MotorAlignmentTest, ForceAlignment_ZeroesTheEncoderWhileHeldThenStopsBeforeCallback)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.settledCount = 2;
    std::size_t polePairs = 7;

    InSequence seq;
    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    bool callbackCalled = false;
    alignment->ForceAlignment(polePairs, config, [&callbackCalled](std::optional<foc::Radians>)
        {
            callbackCalled = true;
        });

    foc::Radians stablePosition{ 1.0f };

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(stablePosition));
    driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(stablePosition));
    driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(stablePosition));
    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(stablePosition));
    EXPECT_CALL(encoderMock, SetZero()).Times(1);
    EXPECT_CALL(driverMock, Stop()).Times(1);
    driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    EXPECT_TRUE(callbackCalled);
}

TEST_F(MotorAlignmentTest, ForceAlignment_WithZeroPosition)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.settledCount = 2;
    std::size_t polePairs = 7;

    EXPECT_CALL(encoderMock, Read())
        .Times(AtLeast(1))
        .WillRepeatedly(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(encoderMock, SetZero()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(polePairs, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    for (std::size_t i = 0; i < config.settledCount; ++i)
        driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    ASSERT_TRUE(result.has_value());
    EXPECT_NEAR(result->Value(), 0.0f, 0.001f);
}

TEST_F(MotorAlignmentTest, ForceAlignment_AbortsWhenTheInjectedCurrentExceedsTheInverterLimit)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.maxSamples = 100;
    config.settledThreshold = foc::Radians{ 0.001f };
    config.settledCount = 5;
    std::size_t polePairs = 7;

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    bool called = false;
    alignment->ForceAlignment(polePairs, config, [&result, &called](std::optional<foc::Radians> offset)
        {
            called = true;
            result = offset;
        });

    const auto overLimit = drivers::ThreePhaseInverterMock::defaultMaxCurrent + 1.0f;
    driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ overLimit }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    EXPECT_TRUE(called);
    EXPECT_FALSE(result.has_value());
}

TEST_F(MotorAlignmentTest, ForceAlignment_AbortsOnOvercurrentInAnyPhaseAndInEitherDirection)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.maxSamples = 100;
    config.settledThreshold = foc::Radians{ 0.001f };
    config.settledCount = 5;
    std::size_t polePairs = 7;

    const auto overLimit = drivers::ThreePhaseInverterMock::defaultMaxCurrent + 1.0f;

    const std::array<foc::PhaseCurrents, 2> offending{ {
        { foc::Ampere{ 0.0f }, foc::Ampere{ overLimit }, foc::Ampere{ 0.0f } },
        { foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ -overLimit } },
    } };

    for (const auto& currents : offending)
    {
        StrictMock<drivers::ThreePhaseInverterMock> driver;
        StrictMock<drivers::EncoderMock> encoder;
        infra::WithSharedAccess<services::MotorAlignmentImpl> subject{ driver, encoder };

        EXPECT_CALL(encoder, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
        EXPECT_CALL(driver, Stop()).Times(2);
        EXPECT_CALL(driver, ThreePhasePwmOutput(_));
        EXPECT_CALL(driver, PhaseCurrentsReady(_, _))
            .WillOnce([&driver](auto, const auto& onDone)
                {
                    driver.StorePhaseCurrentsCallback(onDone);
                });

        std::optional<foc::Radians> result;
        bool called = false;
        subject->ForceAlignment(polePairs, config, [&result, &called](std::optional<foc::Radians> offset)
            {
                called = true;
                result = offset;
            });

        driver.TriggerPhaseCurrentsCallback(currents);
        ExecuteAllActions();

        EXPECT_TRUE(called);
        EXPECT_FALSE(result.has_value());
    }
}

TEST_F(MotorAlignmentTest, ForceAlignment_ContinuesWhileTheInjectedCurrentStaysWithinTheLimit)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.maxSamples = 100;
    config.settledThreshold = foc::Radians{ 0.001f };
    config.settledCount = 5;
    std::size_t polePairs = 7;

    EXPECT_CALL(encoderMock, Read()).Times(AtLeast(1)).WillRepeatedly(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    bool called = false;
    alignment->ForceAlignment(polePairs, config, [&called](std::optional<foc::Radians>)
        {
            called = true;
        });

    const auto withinLimit = drivers::ThreePhaseInverterMock::defaultMaxCurrent - 1.0f;
    driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ withinLimit }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    EXPECT_FALSE(called);
}

TEST_F(MotorAlignmentTest, AReentrantForceAlignmentRejectsTheNewCallerRatherThanDroppingIt)
{
    services::MotorAlignmentImpl::AlignmentConfig config;

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop());
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _));

    bool firstFired = false;
    alignment->ForceAlignment(7, config, [&firstFired](auto)
        {
            firstFired = true;
        });

    bool secondFired = false;
    std::optional<foc::Radians> secondResult{ foc::Radians{ 1.0f } };
    alignment->ForceAlignment(7, config, [&](auto offset)
        {
            secondFired = true;
            secondResult = offset;
        });

    EXPECT_FALSE(firstFired);
    EXPECT_TRUE(secondFired);
    EXPECT_FALSE(secondResult.has_value());
}

TEST_F(MotorAlignmentTest, ARunThatNeverReceivesASampleFailsOnTheStepTimeout)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.timeout = std::chrono::milliseconds{ 500 };

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _));

    bool fired = false;
    std::optional<foc::Radians> result{ foc::Radians{ 1.0f } };
    alignment->ForceAlignment(7, config, [&](auto offset)
        {
            fired = true;
            result = offset;
        });

    ForwardTime(std::chrono::milliseconds{ 501 });

    EXPECT_TRUE(fired);
    EXPECT_FALSE(result.has_value());
}

TEST_F(MotorAlignmentTest, TheStepTimeoutDoesNotFireAfterASuccessfulAlignment)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.timeout = std::chrono::milliseconds{ 500 };
    config.settledCount = 1;
    config.settledThreshold = foc::Radians{ 1.0f };

    EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.25f }));
    EXPECT_CALL(encoderMock, SetZero());
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    std::size_t fired = 0;
    alignment->ForceAlignment(7, config, [&fired](auto)
        {
            ++fired;
        });

    driverMock.TriggerPhaseCurrentsCallback(foc::PhaseCurrents{ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();
    ASSERT_EQ(1u, fired);

    ForwardTime(std::chrono::milliseconds{ 501 });

    EXPECT_EQ(1u, fired);
}

TEST_F(MotorAlignmentTest, AbortStopsTheDriverAndDropsTheCompletion)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    bool fired = false;

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop());
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    alignment->ForceAlignment(7, config, [&fired](auto)
        {
            fired = true;
        });

    EXPECT_CALL(driverMock, Stop());
    alignment->Abort();

    EXPECT_FALSE(fired);

    driverMock.TriggerPhaseCurrentsCallback(foc::PhaseCurrents{ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    EXPECT_FALSE(fired);
}

TEST_F(MotorAlignmentTest, ForceAlignment_ConvergesForARotorRestingOnTheWrapBoundary)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.testVoltage = hal::DutyCycle::FromPercent(20);
    config.maxSamples = 100;
    config.settledThreshold = foc::Radians{ 0.05f };
    config.settledCount = 5;
    std::size_t polePairs = 7;

    constexpr float pi = std::numbers::pi_v<float>;
    const foc::Radians justBelowPi{ pi - 0.005f };
    const foc::Radians justAboveNegativePi{ -pi + 0.005f };

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(justBelowPi));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(encoderMock, SetZero()).Times(1);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(1);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(polePairs, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(justAboveNegativePi))
        .WillOnce(Return(justBelowPi))
        .WillOnce(Return(justAboveNegativePi))
        .WillOnce(Return(justBelowPi))
        .WillRepeatedly(Return(justAboveNegativePi));

    for (std::size_t i = 0; i < config.settledCount; ++i)
        driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
    ExecuteAllActions();

    ASSERT_TRUE(result.has_value());
    EXPECT_NEAR(result->Value(), justAboveNegativePi.Value(), 0.001f);
}

TEST_F(MotorAlignmentTest, AbortWithoutARunInFlightIsANoOp)
{
    alignment->Abort();
}

TEST_F(MotorAlignmentTest, AbortCancelsTimeoutSoCallbackDoesNotFireAfterTimeout)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.timeout = std::chrono::milliseconds{ 500 };

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    bool fired = false;
    alignment->ForceAlignment(7, config, [&fired](auto)
        {
            fired = true;
        });

    alignment->Abort();
    EXPECT_FALSE(fired);

    ForwardTime(std::chrono::milliseconds{ 501 });

    EXPECT_FALSE(fired);
}

TEST_F(MotorAlignmentTest, TheOutcomeIsDeliveredFromTheEventLoopNotFromTheSampleCallback)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.settledCount = 1;
    config.settledThreshold = foc::Radians{ 1.0f };

    EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.25f }));
    EXPECT_CALL(encoderMock, SetZero());
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(7, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    TriggerSettledSamples(1);
    EXPECT_FALSE(result.has_value());

    ExecuteAllActions();
    ASSERT_TRUE(result.has_value());
    EXPECT_NEAR(result->Value(), 0.25f, 0.001f);
}

TEST_F(MotorAlignmentTest, SamplesArrivingBeforeTheOutcomeIsDeliveredAreIgnored)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.settledCount = 1;
    config.settledThreshold = foc::Radians{ 1.0f };

    EXPECT_CALL(encoderMock, Read()).Times(3).WillRepeatedly(Return(foc::Radians{ 0.25f }));
    EXPECT_CALL(encoderMock, SetZero());
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    std::size_t fired = 0;
    alignment->ForceAlignment(7, config, [&fired](auto)
        {
            ++fired;
        });

    TriggerSettledSamples(3);
    ExecuteAllActions();

    EXPECT_EQ(1u, fired);
}

TEST_F(MotorAlignmentTest, TheSettledDecisionAndTheEncoderZeroWaitForTheEventLoop)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.settledCount = 1;
    config.settledThreshold = foc::Radians{ 1.0f };

    EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.25f }));
    EXPECT_CALL(driverMock, Stop());
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    alignment->ForceAlignment(7, config, [](auto) {});
    TriggerSettledSamples(1);
    Mock::VerifyAndClearExpectations(&encoderMock);
    Mock::VerifyAndClearExpectations(&driverMock);

    InSequence sequence;
    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.25f }));
    EXPECT_CALL(encoderMock, SetZero());
    EXPECT_CALL(driverMock, Stop());
    ExecuteAllActions();
}

TEST_F(MotorAlignmentTest, AnAbortBetweenTheSettledSnapshotAndTheDecisionNeitherZeroesNorCompletes)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.settledCount = 1;
    config.settledThreshold = foc::Radians{ 1.0f };

    EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.25f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    bool fired = false;
    alignment->ForceAlignment(7, config, [&fired](auto)
        {
            fired = true;
        });

    TriggerSettledSamples(1);
    alignment->Abort();
    ExecuteAllActions();

    EXPECT_FALSE(fired);
}

TEST_F(MotorAlignmentTest, AnOutcomeQueuedByAnAbortedRunDoesNotCompleteTheNextRun)
{
    services::MotorAlignmentImpl::AlignmentConfig config;
    config.settledCount = 1;
    config.settledThreshold = foc::Radians{ 1.0f };

    EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.25f }));
    EXPECT_CALL(driverMock, Stop()).Times(3);
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_)).Times(2);
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .Times(2)
        .WillRepeatedly([this](auto, const auto& cb)
            {
                driverMock.StorePhaseCurrentsCallback(cb);
            });

    alignment->ForceAlignment(7, config, [](auto) {});
    TriggerSettledSamples(1);
    alignment->Abort();

    bool fired = false;
    alignment->ForceAlignment(7, config, [&fired](auto)
        {
            fired = true;
        });
    ExecuteAllActions();

    EXPECT_FALSE(fired);
}

namespace
{
    class MotorAlignmentPhaseContinuityTest
        : public MotorAlignmentTest
    {
    public:
        static constexpr float expectedPhaseA{ 2.4f };

        MotorAlignmentPhaseContinuityTest()
        {
            config.testVoltage = hal::DutyCycle::FromPercent(20);
            config.settledThreshold = foc::Radians{ 0.001f };
            config.settledCount = 5;
            config.phaseResistance = foc::Ohm{ 1.0f };
            config.busVoltage = foc::Volts{ 24.0f };
        }

        std::optional<foc::Radians> Align(foc::PhaseCurrents settled, bool aligns)
        {
            EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.3f }));
            EXPECT_CALL(driverMock, Stop()).Times(2);
            EXPECT_CALL(encoderMock, SetZero()).Times(aligns ? 1 : 0);
            EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
            EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
                .WillOnce([this](auto, const auto& onDone)
                    {
                        driverMock.StorePhaseCurrentsCallback(onDone);
                    });

            std::optional<foc::Radians> result{ foc::Radians{ -1.0f } };
            alignment->ForceAlignment(4, config, [&result](std::optional<foc::Radians> offset)
                {
                    result = offset;
                });

            for (std::size_t sample = 0; sample != config.settledCount; ++sample)
                driverMock.TriggerPhaseCurrentsCallback(settled);
            ExecuteAllActions();

            return result;
        }

        static foc::PhaseCurrents Currents(float a, float b, float c)
        {
            return { foc::Ampere{ a }, foc::Ampere{ b }, foc::Ampere{ c } };
        }

        services::MotorAlignment::AlignmentConfig config;
    };
}

TEST_F(MotorAlignmentPhaseContinuityTest, PhasesCarryingTheirCurrentAlign)
{
    EXPECT_TRUE(Align(Currents(2.2f, -1.1f, -1.1f), true).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, ADisconnectedMotorFailsAsAMissingPhaseWithoutZeroingTheEncoder)
{
    EXPECT_FALSE(Align(Currents(0.01f, -0.004f, -0.006f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, AnOpenPhaseAIsAMissingPhase)
{
    EXPECT_FALSE(Align(Currents(0.0f, 0.01f, -0.01f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, AnOpenPhaseBIsAMissingPhase)
{
    EXPECT_FALSE(Align(Currents(1.8f, 0.0f, -1.8f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, AnOpenPhaseCIsAMissingPhase)
{
    EXPECT_FALSE(Align(Currents(1.8f, -1.8f, 0.0f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, PhaseAJustAboveAQuarterOfItsExpectedCurrentAligns)
{
    const auto a = 0.27f * expectedPhaseA;
    EXPECT_TRUE(Align(Currents(a, -a / 2.0f, -a / 2.0f), true).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, PhaseAJustBelowAQuarterOfItsExpectedCurrentIsAMissingPhase)
{
    const auto a = 0.23f * expectedPhaseA;
    EXPECT_FALSE(Align(Currents(a, -a / 2.0f, -a / 2.0f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, PhaseBJustBelowAQuarterOfItsShareIsAMissingPhase)
{
    EXPECT_FALSE(Align(Currents(2.4f, -0.23f * 1.2f, -2.1f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, WithoutAResistanceTheRatioStillFindsAnOpenPhase)
{
    config.phaseResistance = foc::Ohm{ 0.0f };

    EXPECT_FALSE(Align(Currents(2.0f, 0.0f, -2.0f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, WithoutAResistanceNoCurrentAtAllCannotBeJudged)
{
    config.phaseResistance = foc::Ohm{ 0.0f };

    EXPECT_TRUE(Align(Currents(0.0f, 0.0f, 0.0f), true).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, OnlyTheSettledSamplesAreJudged)
{
    EXPECT_CALL(encoderMock, Read())
        .WillOnce(Return(foc::Radians{ 0.0f }))
        .WillOnce(Return(foc::Radians{ 0.2f }))
        .WillOnce(Return(foc::Radians{ 0.4f }))
        .WillRepeatedly(Return(foc::Radians{ 0.5f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(encoderMock, SetZero());
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(4, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    for (std::size_t sample = 0; sample != 3; ++sample)
        driverMock.TriggerPhaseCurrentsCallback(Currents(0.0f, 0.0f, 0.0f));
    for (std::size_t sample = 0; sample != config.settledCount; ++sample)
        driverMock.TriggerPhaseCurrentsCallback(Currents(2.4f, -1.2f, -1.2f));
    ExecuteAllActions();

    EXPECT_TRUE(result.has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, ASlowlyRisingCurrentInAWindingThatIsAlreadyAlignedAligns)
{
    config.phaseInductance = foc::Henry{ 0.05f };
    EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.3f }));
    EXPECT_CALL(driverMock, Stop()).Times(2);
    EXPECT_CALL(encoderMock, SetZero());
    EXPECT_CALL(driverMock, ThreePhasePwmOutput(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
        .WillOnce([this](auto, const auto& onDone)
            {
                driverMock.StorePhaseCurrentsCallback(onDone);
            });

    std::optional<foc::Radians> result;
    alignment->ForceAlignment(4, config, [&result](std::optional<foc::Radians> offset)
        {
            result = offset;
        });

    for (std::size_t sample = 1; sample <= config.settledCount; ++sample)
    {
        const auto a = expectedPhaseA * (1.0f - std::exp(-static_cast<float>(sample) * 0.001f / 0.05f));
        driverMock.TriggerPhaseCurrentsCallback(Currents(a, -a / 2.0f, -a / 2.0f));
    }
    ExecuteAllActions();

    EXPECT_TRUE(result.has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, AHighInductanceWindingThatCarriesNoCurrentIsStillAMissingPhase)
{
    config.phaseInductance = foc::Henry{ 0.05f };

    EXPECT_FALSE(Align(Currents(0.0f, 0.0f, 0.0f), false).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentPhaseContinuityTest, ANewRunForgetsAMissingPhaseFoundBefore)
{
    EXPECT_FALSE(Align(Currents(0.0f, 0.0f, 0.0f), false).has_value());
    ASSERT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());

    EXPECT_TRUE(Align(Currents(2.4f, -1.2f, -1.2f), true).has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

namespace
{
    class MotorAlignmentFollowTest
        : public MotorAlignmentTest
    {
    public:
        static constexpr std::size_t polePairs{ 4 };
        static constexpr float start{ 1.0f };
        static constexpr float quarterTurn{ std::numbers::pi_v<float> / 2.0f / static_cast<float>(polePairs) };

        MotorAlignmentFollowTest()
        {
            config.testVoltage = hal::DutyCycle::FromPercent(20);
            config.settledThreshold = foc::Radians{ 0.001f };
            config.settledCount = 3;
            config.followStep = foc::Radians{ std::numbers::pi_v<float> / 2.0f };
            config.followDwell = 5;
            config.phaseResistance = foc::Ohm{ 1.0f };
            config.busVoltage = foc::Volts{ 24.0f };

            EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Invoke([this]()
                {
                    return foc::Radians{ position };
                }));
            EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _))
                .WillOnce([this](auto, const auto& onDone)
                    {
                        driverMock.StorePhaseCurrentsCallback(onDone);
                    });
        }

        void Start(bool aligns)
        {
            InSequence sequence;
            EXPECT_CALL(driverMock, Stop());
            EXPECT_CALL(driverMock, ThreePhasePwmOutput(PhasePwmDutyCyclesEq(firstHoldDuties)));
            EXPECT_CALL(driverMock, ThreePhasePwmOutput(PhasePwmDutyCyclesEq(alignmentDuties)));
            if (aligns)
                EXPECT_CALL(encoderMock, SetZero());
            EXPECT_CALL(driverMock, Stop());

            alignment->ForceAlignment(polePairs, config, [this](std::optional<foc::Radians> offset)
                {
                    result = offset;
                });
        }

        void Samples(std::size_t count, float at, foc::PhaseCurrents currents = { foc::Ampere{ 2.0f }, foc::Ampere{ -1.0f }, foc::Ampere{ -1.0f } })
        {
            position = at;
            for (std::size_t sample = 0; sample != count; ++sample)
                driverMock.TriggerPhaseCurrentsCallback(currents);
        }

        void SwingingSamples(std::size_t count, foc::PhaseCurrents currents)
        {
            for (std::size_t sample = 0; sample != count; ++sample)
            {
                position = start + (sample % 2 == 0 ? 0.05f : -0.05f);
                driverMock.TriggerPhaseCurrentsCallback(currents);
            }
        }

        void SettleFirstHold()
        {
            Samples(config.settledCount + 1, start);
        }

        std::optional<foc::Radians> Finish()
        {
            ExecuteAllActions();
            return result;
        }

        const foc::PhasePwmDutyCycles firstHoldDuties{ hal::DutyCycle::FromPercent(50), hal::DutyCycle::FromRatio(5866, 10000), hal::DutyCycle::FromRatio(4134, 10000) };
        const foc::PhasePwmDutyCycles alignmentDuties{ hal::DutyCycle::FromPercent(60), hal::DutyCycle::FromPercent(45), hal::DutyCycle::FromPercent(45) };
        services::MotorAlignment::AlignmentConfig config;
        float position{ start };
        std::optional<foc::Radians> result{ foc::Radians{ -1.0f } };
    };
}

TEST_F(MotorAlignmentFollowTest, AWindingStillSwingingFromTheFirstHoldIsNotAMissingPhase)
{
    config.phaseInductance = foc::Henry{ 0.007f };
    Start(true);
    Samples(config.settledCount, start, { foc::Ampere{ 0.0f }, foc::Ampere{ 2.08f }, foc::Ampere{ -2.08f } });

    position = start - quarterTurn;
    for (std::size_t sample = 1; sample <= config.followDwell + config.settledCount; ++sample)
    {
        const auto decay = std::exp(-static_cast<float>(sample) * 0.001f / 0.007f);
        driverMock.TriggerPhaseCurrentsCallback({ foc::Ampere{ 2.4f * (1.0f - decay) }, foc::Ampere{ -1.2f + 3.28f * decay }, foc::Ampere{ -1.2f - 0.88f * decay } });
    }

    EXPECT_TRUE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, AnEncoderThatFollowsTheFieldAligns)
{
    Start(true);
    SettleFirstHold();
    Samples(config.followDwell + config.settledCount + 1, start - quarterTurn);

    EXPECT_TRUE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, AStuckEncoderOrALockedRotorFailsWithoutZeroing)
{
    Start(false);
    SettleFirstHold();
    Samples(config.followDwell + config.settledCount + 1, start);

    EXPECT_FALSE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::encoderNotFollowing, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, AnEncoderCountingTheWrongWayFails)
{
    Start(false);
    SettleFirstHold();
    Samples(config.followDwell + config.settledCount + 1, start + quarterTurn);

    EXPECT_FALSE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::encoderNotFollowing, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, ATravelOfTheWrongScaleFails)
{
    Start(false);
    SettleFirstHold();
    Samples(config.followDwell + config.settledCount + 1, start - 0.3f * quarterTurn);

    EXPECT_FALSE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::encoderNotFollowing, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, ATravelHeldShortByFrictionStillAligns)
{
    Start(true);
    SettleFirstHold();
    Samples(config.followDwell + config.settledCount + 1, start - 0.8f * quarterTurn);

    EXPECT_TRUE(Finish().has_value());
}

TEST_F(MotorAlignmentFollowTest, AMissingPhaseIsReportedBeforeTheEncoder)
{
    Start(false);
    SettleFirstHold();
    Samples(config.followDwell + config.settledCount + 1, start, { foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });

    EXPECT_FALSE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, AnOpenPhaseThatLeavesTheRotorSwingingIsAMissingPhase)
{
    config.maxSamples = 20;
    Start(false);
    SwingingSamples(config.maxSamples, { foc::Ampere{ 0.0f }, foc::Ampere{ 2.08f }, foc::Ampere{ -2.08f } });
    SwingingSamples(config.followDwell + config.settledCount, { foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });

    EXPECT_FALSE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, AnOpenPhaseThatLeavesTheRotorSwingingInTheSecondHoldIsAMissingPhase)
{
    config.maxSamples = 20;
    Start(false);
    SettleFirstHold();
    SwingingSamples(config.maxSamples, { foc::Ampere{ 1.8f }, foc::Ampere{ -1.8f }, foc::Ampere{ 0.0f } });

    EXPECT_FALSE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::phaseMissing, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, ARotorThatNeverSettlesWithEveryPhaseConnectedFailsWithoutAReason)
{
    config.maxSamples = 20;
    Start(false);
    SwingingSamples(config.maxSamples, { foc::Ampere{ 0.0f }, foc::Ampere{ 2.08f }, foc::Ampere{ -2.08f } });
    SwingingSamples(config.followDwell + config.settledCount, { foc::Ampere{ 2.4f }, foc::Ampere{ -1.2f }, foc::Ampere{ -1.2f } });

    EXPECT_FALSE(Finish().has_value());
    EXPECT_EQ(services::MotorAlignment::Failure::none, alignment->LastFailure());
}

TEST_F(MotorAlignmentFollowTest, ARotorThatStartsToTurnWithinTheDwellIsNotTakenForSettled)
{
    Start(true);
    SettleFirstHold();
    Samples(config.followDwell - 1, start);
    Samples(config.settledCount + 2, start - quarterTurn);

    EXPECT_TRUE(Finish().has_value());
}
