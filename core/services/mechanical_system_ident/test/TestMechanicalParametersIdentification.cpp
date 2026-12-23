#include "core/foc/interfaces/test_doubles/ExecutionMock.hpp"
#include "core/foc/interfaces/test_doubles/FocMock.hpp"
#include "core/foc/transforms/TransformsClarkePark.hpp"
#include "core/platform_abstraction/interfaces/test_doubles/DriversMock.hpp"
#include "core/services/mechanical_system_ident/MechanicalParametersIdentificationImpl.hpp"
#include "infra/timer/test_helper/ClockFixture.hpp"
#include "infra/util/WithSharedAccess.hpp"
#include "numerical/math/AngleUtilities.hpp"
#include "numerical/math/FastTrigonometry.hpp"
#include <algorithm>
#include <cmath>
#include <gmock/gmock.h>
#include <limits>
#include <numbers>
#include <random>
#include <vector>

namespace
{
    using namespace testing;

    constexpr uint32_t baseFrequency = 20000;
    constexpr uint32_t outerLoopFrequency = 1000;
    constexpr float samplingPeriod = 1.0f / static_cast<float>(baseFrequency);
    constexpr float torqueConstant = 0.1f;
    constexpr float polePairs = 7.0f;

    constexpr float trueInertia = 2.0e-4f;
    constexpr float trueFriction = 1.5e-3f;
    constexpr float trueCoulomb = 5.0e-3f;

    services::MechanicalParametersIdentification::Config DefaultConfig()
    {
        auto config = services::MechanicalParametersIdentification::Config{};
        config.timeout = std::chrono::seconds{ 5 };
        return config;
    }

    foc::PhaseCurrents CurrentsProducing(float torque, float position)
    {
        const auto electricalAngle = position * polePairs;
        const auto cosine = math::FastCosine(electricalAngle);
        const auto sine = math::FastSine(electricalAngle);
        const foc::ClarkePark transform;

        const auto unitGain = transform.Forward(transform.Inverse(foc::RotatingFrame{ 0.0f, 1.0f }, cosine, sine), cosine, sine).q;
        const auto phases = transform.Inverse(foc::RotatingFrame{ 0.0f, torque / torqueConstant / unitGain }, cosine, sine);

        return foc::PhaseCurrents{ foc::Ampere{ phases.a }, foc::Ampere{ phases.b }, foc::Ampere{ phases.c } };
    }

    foc::Ampere QuadratureCurrentOf(const foc::PhaseCurrents& phases, foc::Radians position)
    {
        const auto electricalAngle = position.Value() * polePairs;
        const foc::ClarkePark transform;

        return foc::Ampere{ transform.Forward(foc::ThreePhase{ phases.a.Value(), phases.b.Value(), phases.c.Value() }, math::FastCosine(electricalAngle), math::FastSine(electricalAngle)).q };
    }

    class MechanicalParametersIdentificationTest
        : public ::testing::Test
        , public infra::ClockFixture
    {
    public:
        void TearDown() override
        {
            ExecuteAllActions();
        }

        StrictMock<foc::SpeedCommandableMock> controllerMock;
        StrictMock<foc::ControllableMock> driveMock;
        StrictMock<foc::PhaseCurrentsObservableMock> observableMock;
        StrictMock<drivers::ThreePhaseInverterMock> driverMock;
        StrictMock<drivers::EncoderMock> encoderMock;
        infra::Execute setFrequencies{ [this]()
            {
                EXPECT_CALL(controllerMock, SpeedCommandFrequency()).WillRepeatedly(Return(hal::Hertz{ outerLoopFrequency }));
                EXPECT_CALL(driverMock, BaseFrequency()).WillRepeatedly(Return(hal::Hertz{ baseFrequency }));
            } };
        infra::WithSharedAccess<services::MechanicalParametersIdentificationImpl> identification{ controllerMock, driveMock, observableMock, driverMock, encoderMock };

        float position{ 0.0f };
        float previousPosition{ 0.0f };
        float previousSpeed{ 0.0f };
        float lastSpeed{ 0.0f };
        float lastAcceleration{ 0.0f };
        std::size_t sampleIndex{ 0 };

        void Publish(const foc::PhaseCurrents& phases)
        {
            const auto position = encoderMock.Read();
            observableMock.Publish(phases, QuadratureCurrentOf(phases, position), position);
        }

        void ExpectRunStarted()
        {
            EXPECT_CALL(observableMock, RegisterPhaseCurrentsObserver(_))
                .WillOnce(Invoke([this](const infra::Function<void(const foc::PhaseCurrents&, foc::Ampere, foc::Radians)>& observer)
                    {
                        observableMock.StoreObserver(observer);
                    }));
            EXPECT_CALL(driveMock, Start());
            EXPECT_CALL(controllerMock, EnableSpeedCommand());
        }

        void ExpectDriveReleased(Cardinality times = Exactly(1))
        {
            EXPECT_CALL(driveMock, Stop()).Times(times);
            EXPECT_CALL(controllerMock, DisableSpeedCommand()).Times(times);
            EXPECT_CALL(observableMock, UnregisterPhaseCurrentsObserver())
                .Times(times)
                .WillRepeatedly(Invoke([this]()
                    {
                        observableMock.ReleaseObserver();
                    }));
        }

        void ExpectUnbiasedInertiaOnCoarseEncoder(float countsPerRevolution, float tolerance);

        void GivenEncoderFollowsTheProfile()
        {
            EXPECT_CALL(encoderMock, Read())
                .WillRepeatedly(Invoke([this]()
                    {
                        return foc::Radians{ position };
                    }));
        }

        void AdvanceProfile()
        {
            constexpr float samplesPerCycle = 4000.0f;
            constexpr float speedAmplitude = 9.0f;
            constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;
            const auto phase = twoPi * static_cast<float>(sampleIndex) / samplesPerCycle;
            const auto speedCommand = speedAmplitude * (1.0f - std::cos(phase));
            lastSpeed = speedCommand;
            lastAcceleration = speedAmplitude * std::sin(phase) * twoPi / samplesPerCycle / samplingPeriod;
            ++sampleIndex;

            position += speedCommand * samplingPeriod;
        }

        void PublishConsistentSample()
        {
            AdvanceProfile();
            const auto torque = trueCoulomb + trueInertia * lastAcceleration + trueFriction * lastSpeed;
            Publish(CurrentsProducing(torque, position));
        }

        void ExpectPowerStageStoppedImmediately()
        {
            EXPECT_CALL(observableMock, StopPowerStage());
        }

        void ElapseSample()
        {
            ForwardTime(std::chrono::microseconds{ 1000000 / baseFrequency });
        }

        void ElapseTick()
        {
            ForwardTime(std::chrono::milliseconds{ 1 });
        }

        void PublishCurrents(float a = 1.0f, float b = -0.5f, float c = -0.5f)
        {
            Publish(foc::PhaseCurrents{ foc::Ampere{ a }, foc::Ampere{ b }, foc::Ampere{ c } });
        }

        struct MotorModel
        {
            float inertia{ 1e-3f };
            float friction{ 5e-3f };
            float coulomb{ 2e-2f };
            float torqueConstant{ 0.1f };
            std::size_t polePairs{ 1 };
        };

        class Excitation
        {
        public:
            explicit Excitation(const MotorModel& model)
                : model(model)
            {}

            foc::Radians Position() const
            {
                return foc::Radians{ amplitude * (1.0f - std::cos(2.0f * std::numbers::pi_v<float> * frequency * static_cast<float>(sample) * samplingPeriod)) };
            }

            void Advance()
            {
                ++sample;
                const auto position = Position().Value();
                const auto speed = math::WrapToPi(position - previousPosition) / samplingPeriod;
                const auto acceleration = (speed - previousSpeed) / samplingPeriod;
                previousPosition = position;
                previousSpeed = speed;
                torque = model.coulomb + model.inertia * acceleration + model.friction * speed;
            }

            foc::PhaseCurrents Currents() const
            {
                const auto electricalAngle = Position().Value() * static_cast<float>(model.polePairs);
                const auto cosine = math::FastCosine(electricalAngle);
                const auto sine = math::FastSine(electricalAngle);
                const auto quadrature = torque / model.torqueConstant / (cosine * cosine + sine * sine);
                const auto phases = foc::ClarkePark{}.Inverse(foc::RotatingFrame{ 0.0f, quadrature }, cosine, sine);
                return foc::PhaseCurrents{ foc::Ampere{ phases.a }, foc::Ampere{ phases.b }, foc::Ampere{ phases.c } };
            }

        private:
            MotorModel model;
            float samplingPeriod{ 1.0f / 10000.0f };
            float amplitude{ 0.5f };
            float frequency{ 10.0f };
            std::size_t sample{ 0 };
            float previousPosition{ 0.0f };
            float previousSpeed{ 0.0f };
            float torque{ 0.0f };
        };

        void ExpectEncoderToFollow(Excitation& excitation)
        {
            EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Invoke([&excitation]()
                {
                    return excitation.Position();
                }));
        }

        void PublishExcitation(Excitation& excitation, std::size_t samples)
        {
            for (std::size_t i = 0; i != samples; ++i)
            {
                excitation.Advance();
                Publish(excitation.Currents());
            }
        }

        static constexpr std::size_t samplesUntilConvergence{ 1000 };
    };
}

TEST_F(MechanicalParametersIdentificationTest, estimate_friction_starts_the_drive_from_standstill)
{
    auto config = DefaultConfig();

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(foc::RadiansPerSecond{ 0.0f }));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [](auto, auto) {});

    EXPECT_TRUE(observableMock.HasObserver());

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, estimate_friction_never_claims_the_inverter_callback_slot)
{
    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_));
    EXPECT_CALL(driverMock, PhaseCurrentsReady(_, _)).Times(0);

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(), [](auto, auto) {});

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, a_sample_brings_its_rotor_angle_so_the_encoder_is_read_only_to_start_the_run)
{
    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(), [](auto, auto) {});

    for (int sample = 1; sample != 100; ++sample)
        observableMock.Publish(foc::PhaseCurrents{ foc::Ampere{ 0.0f }, foc::Ampere{ 0.1f }, foc::Ampere{ -0.1f } }, foc::Ampere{ 0.1f }, foc::Radians{ 1.0e-3f * static_cast<float>(sample) });

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, the_excitation_trajectory_alternates_between_two_speed_levels)
{
    auto config = DefaultConfig();
    config.dwellTime = std::chrono::milliseconds{ 100 };

    std::vector<float> commands;

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_))
        .WillRepeatedly(Invoke([&commands](foc::RadiansPerSecond speed)
            {
                commands.push_back(speed.Value());
            }));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [](auto, auto) {});

    ForwardTime(std::chrono::milliseconds{ 360 });

    std::vector<float> plateaus;
    for (const auto command : commands)
        if ((command == config.dwellSpeed.Value() || command == config.targetSpeed.Value()) && (plateaus.empty() || plateaus.back() != command))
            plateaus.push_back(command);

    const std::vector<float> expected{ config.dwellSpeed.Value(), config.targetSpeed.Value(), config.dwellSpeed.Value(), config.targetSpeed.Value() };
    EXPECT_EQ(plateaus, expected);

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, the_commanded_speed_never_changes_faster_than_the_slew_rate)
{
    auto config = DefaultConfig();
    config.dwellTime = std::chrono::milliseconds{ 100 };
    config.speedSlewRate = 500.0f;

    std::vector<float> commands;

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_))
        .WillRepeatedly(Invoke([&commands](foc::RadiansPerSecond speed)
            {
                commands.push_back(speed.Value());
            }));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [](auto, auto) {});

    ForwardTime(std::chrono::milliseconds{ 310 });

    ASSERT_GT(commands.size(), 100u);
    EXPECT_EQ(commands.front(), 0.0f);
    for (std::size_t i = 1; i != commands.size(); ++i)
        EXPECT_LE(std::abs(commands[i] - commands[i - 1]), config.speedSlewRate * 0.001f + 1e-3f);

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, a_config_without_a_positive_slew_rate_is_rejected_immediately)
{
    auto config = DefaultConfig();
    config.speedSlewRate = 0.0f;

    bool fired = false;

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&fired](auto friction, auto inertia)
        {
            fired = true;
            EXPECT_FALSE(friction.has_value());
            EXPECT_FALSE(inertia.has_value());
        });

    EXPECT_TRUE(fired);
    EXPECT_FALSE(identification->IsRunning());
}

TEST_F(MechanicalParametersIdentificationTest, a_config_without_a_usable_trajectory_is_rejected_immediately)
{
    auto config = DefaultConfig();
    config.dwellSpeed = config.targetSpeed;

    bool fired = false;

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&fired](auto friction, auto inertia)
        {
            fired = true;
            EXPECT_FALSE(friction.has_value());
            EXPECT_FALSE(inertia.has_value());
        });

    EXPECT_TRUE(fired);
    EXPECT_FALSE(identification->IsRunning());
}

TEST_F(MechanicalParametersIdentificationTest, a_config_whose_envelope_is_not_positive_is_rejected_immediately)
{
    auto config = DefaultConfig();
    config.maxCurrent = foc::Ampere{ 0.0f };

    bool fired = false;

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&fired](auto, auto)
        {
            fired = true;
        });

    EXPECT_TRUE(fired);
    EXPECT_FALSE(identification->IsRunning());
}

TEST_F(MechanicalParametersIdentificationTest, a_run_without_a_torque_constant_is_rejected_immediately)
{
    bool fired = false;

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ 0.0f }, 7, DefaultConfig(),
        [&fired](auto, auto)
        {
            fired = true;
        });

    EXPECT_TRUE(fired);
    EXPECT_FALSE(identification->IsRunning());
}

TEST_F(MechanicalParametersIdentificationTest, estimate_friction_timeout_calls_done_with_nullopt)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::milliseconds{ 500 };
    config.dwellTime = std::chrono::milliseconds{ 250 };

    std::optional<foc::NewtonMeterSecondPerRadian> resultFriction = foc::NewtonMeterSecondPerRadian{ 99.0f };
    std::optional<foc::NewtonMeterSecondSquared> resultInertia = foc::NewtonMeterSecondSquared{ 99.0f };

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [&](auto friction, auto inertia)
        {
            resultFriction = friction;
            resultInertia = inertia;
        });

    ForwardTime(std::chrono::milliseconds{ 500 } + std::chrono::milliseconds{ 1 });

    EXPECT_FALSE(resultFriction.has_value());
    EXPECT_FALSE(resultInertia.has_value());
}

TEST_F(MechanicalParametersIdentificationTest, concurrent_estimate_friction_call_is_rejected_immediately)
{
    bool firstCallbackCalled = false;
    bool secondCallbackCalled = false;

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(),
        [&](auto, auto)
        {
            firstCallbackCalled = true;
        });

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(),
        [&](auto friction, auto inertia)
        {
            secondCallbackCalled = true;
            EXPECT_FALSE(friction.has_value());
            EXPECT_FALSE(inertia.has_value());
        });

    EXPECT_FALSE(firstCallbackCalled);
    EXPECT_TRUE(secondCallbackCalled);

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, abort_releases_the_drive_and_drops_the_completion)
{
    bool fired = false;

    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(), [&](auto, auto)
        {
            fired = true;
        });

    ExpectDriveReleased();
    identification->Abort();

    EXPECT_FALSE(fired);
    EXPECT_FALSE(observableMock.HasObserver());

    ForwardTime(std::chrono::seconds{ 10 });
    EXPECT_FALSE(fired);
}

TEST_F(MechanicalParametersIdentificationTest, abort_without_a_run_in_flight_is_a_no_op)
{
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, is_running_returns_false_when_not_started)
{
    EXPECT_FALSE(identification->IsRunning());
}

TEST_F(MechanicalParametersIdentificationTest, is_running_returns_true_while_estimating)
{
    EXPECT_CALL(encoderMock, Read()).WillOnce(Return(foc::Radians{ 0.0f }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(), [](auto, auto) {});

    EXPECT_TRUE(identification->IsRunning());

    ExpectDriveReleased();
    identification->Abort();
    EXPECT_FALSE(identification->IsRunning());
}

TEST_F(MechanicalParametersIdentificationTest, a_run_that_has_not_converged_keeps_the_drive_turning)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };

    struct Result
    {
        bool fired = false;
        std::optional<foc::NewtonMeterSecondPerRadian> friction;
        std::optional<foc::NewtonMeterSecondSquared> inertia;
    } outcome;

    std::size_t callIndex = 0;
    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([&]()
            {
                const std::size_t index = (callIndex == 0) ? 0u : (callIndex + 1) / 2;
                ++callIndex;
                const float pos = static_cast<float>(index) * static_cast<float>(index) * 1e-7f;
                return foc::Radians{ pos };
            }));

    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased(AtMost(1));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&outcome](auto f, auto i)
        {
            outcome.fired = true;
            outcome.friction = f;
            outcome.inertia = i;
        });

    for (std::size_t i = 0; i != 2000 && !outcome.fired; ++i)
    {
        PublishCurrents();
        ElapseSample();
    }

    EXPECT_EQ(outcome.fired, !observableMock.HasObserver());

    if (!outcome.fired)
    {
        ExpectDriveReleased();
        identification->Abort();
    }
}

TEST_F(MechanicalParametersIdentificationTest, a_consistent_excited_run_reports_the_identified_mechanics)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };

    struct Outcome
    {
        bool fired = false;
        std::optional<foc::NewtonMeterSecondPerRadian> friction;
        std::optional<foc::NewtonMeterSecondSquared> inertia;
    } outcome;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&outcome](auto b, auto j)
        {
            outcome.fired = true;
            outcome.friction = b;
            outcome.inertia = j;
        });

    for (std::size_t i = 0; i != 400000 && !outcome.fired; ++i)
    {
        PublishConsistentSample();
        ElapseSample();
    }

    ASSERT_TRUE(outcome.fired);
    ASSERT_TRUE(outcome.inertia.has_value());
    ASSERT_TRUE(outcome.friction.has_value());
    EXPECT_NEAR(outcome.inertia->Value(), trueInertia, trueInertia * 0.2f);
    EXPECT_NEAR(outcome.friction->Value(), trueFriction, trueFriction * 0.2f);
    EXPECT_FALSE(observableMock.HasObserver());
}

TEST_F(MechanicalParametersIdentificationTest, a_coarse_encoder_run_converges_inside_the_default_timeout)
{
    constexpr float countsPerRevolution = 4000.0f;
    constexpr float countAngle = 2.0f * std::numbers::pi_v<float> / countsPerRevolution;

    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 5 };

    struct Outcome
    {
        bool fired = false;
        std::optional<foc::NewtonMeterSecondPerRadian> friction;
        std::optional<foc::NewtonMeterSecondSquared> inertia;
    } outcome;

    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([this]()
            {
                return foc::Radians{ std::floor(position / countAngle) * countAngle };
            }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&outcome](auto b, auto j)
        {
            outcome.fired = true;
            outcome.friction = b;
            outcome.inertia = j;
        });

    for (std::size_t i = 0; i != 100000 && !outcome.fired; ++i)
    {
        PublishConsistentSample();
        ElapseSample();
    }

    ASSERT_TRUE(outcome.fired);
    ASSERT_TRUE(outcome.inertia.has_value());
    EXPECT_NEAR(outcome.inertia->Value(), trueInertia, trueInertia * 0.3f);
}

TEST_F(MechanicalParametersIdentificationTest, a_coarse_encoder_run_schedules_nothing_from_the_control_interrupt)
{
    constexpr float countsPerRevolution = 4000.0f;
    constexpr float countAngle = 2.0f * std::numbers::pi_v<float> / countsPerRevolution;

    bool fired = false;
    bool estimated = false;
    bool scheduledFromTheInterrupt = false;

    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([this]()
            {
                return foc::Radians{ std::floor(position / countAngle) * countAngle };
            }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(), [&fired, &estimated](auto b, auto j)
        {
            fired = true;
            estimated = b.has_value() && j.has_value();
        });

    for (std::size_t i = 0; i != 100000 && !fired; ++i)
    {
        PublishConsistentSample();
        scheduledFromTheInterrupt = scheduledFromTheInterrupt || !IsIdle();
        ElapseSample();
    }

    EXPECT_FALSE(scheduledFromTheInterrupt);
    EXPECT_TRUE(fired);
    EXPECT_TRUE(estimated);
}

TEST_F(MechanicalParametersIdentificationTest, a_continuous_encoder_run_fits_a_window_per_sample_without_scheduling_from_the_control_interrupt)
{
    bool fired = false;
    bool estimated = false;
    bool scheduledFromTheInterrupt = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, DefaultConfig(), [&fired, &estimated](auto b, auto j)
        {
            fired = true;
            estimated = b.has_value() && j.has_value();
        });

    for (std::size_t i = 0; i != 100000 && !fired; ++i)
    {
        PublishConsistentSample();
        scheduledFromTheInterrupt = scheduledFromTheInterrupt || !IsIdle();
        ElapseSample();
    }

    EXPECT_FALSE(scheduledFromTheInterrupt);
    EXPECT_TRUE(fired);
    EXPECT_TRUE(estimated);
}

void MechanicalParametersIdentificationTest::ExpectUnbiasedInertiaOnCoarseEncoder(float countsPerRevolution, float tolerance)
{
    const float countAngle = 2.0f * std::numbers::pi_v<float> / countsPerRevolution;

    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 1000.0f };

    const auto dwellSamples = static_cast<std::size_t>(std::chrono::duration<float>(config.dwellTime).count() / samplingPeriod);
    const auto slewStep = config.speedSlewRate * samplingPeriod;

    bool fired = false;
    std::optional<foc::NewtonMeterSecondSquared> inertia;

    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([this, countAngle]()
            {
                return foc::Radians{ std::floor(position / countAngle) * countAngle };
            }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto, auto j)
        {
            fired = true;
            inertia = j;
        });

    float speed = 0.0f;

    std::size_t samples = 0;

    for (; samples != 400000 && !fired; ++samples)
    {
        const auto level = (samples / dwellSamples) % 2 == 0 ? config.dwellSpeed.Value() : config.targetSpeed.Value();
        const auto change = std::clamp(level - speed, -slewStep, slewStep);
        const auto acceleration = change / samplingPeriod;

        speed += change;
        position += speed * samplingPeriod;

        Publish(CurrentsProducing(trueCoulomb + trueInertia * acceleration + trueFriction * speed, position));
        ElapseSample();
    }

    ASSERT_TRUE(fired);
    ASSERT_TRUE(inertia.has_value());
    EXPECT_NEAR(inertia->Value(), trueInertia, trueInertia * tolerance);
    EXPECT_LT(samples, 30000u);
}

TEST_F(MechanicalParametersIdentificationTest, a_slewed_two_level_run_on_a_coarse_encoder_reports_the_inertia_without_bias)
{
    ExpectUnbiasedInertiaOnCoarseEncoder(4000.0f, 0.01f);
}

TEST_F(MechanicalParametersIdentificationTest, a_slewed_two_level_run_on_a_very_coarse_encoder_reports_the_inertia_without_bias)
{
    ExpectUnbiasedInertiaOnCoarseEncoder(1000.0f, 0.01f);
}

TEST_F(MechanicalParametersIdentificationTest, a_slewed_two_level_run_on_a_noisy_continuous_encoder_reports_the_inertia)
{
    constexpr float positionNoise = 2.0e-4f;

    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 1000.0f };

    const auto dwellSamples = static_cast<std::size_t>(std::chrono::duration<float>(config.dwellTime).count() / samplingPeriod);
    const auto slewStep = config.speedSlewRate * samplingPeriod;

    std::mt19937 engine{ 11 };
    std::normal_distribution<float> noise{ 0.0f, positionNoise };

    bool fired = false;
    std::optional<foc::NewtonMeterSecondSquared> inertia;

    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([&]()
            {
                return foc::Radians{ position + noise(engine) };
            }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto, auto j)
        {
            fired = true;
            inertia = j;
        });

    float speed = 0.0f;

    std::size_t samples = 0;

    for (; samples != 400000 && !fired; ++samples)
    {
        const auto level = (samples / dwellSamples) % 2 == 0 ? config.dwellSpeed.Value() : config.targetSpeed.Value();
        const auto change = std::clamp(level - speed, -slewStep, slewStep);
        const auto acceleration = change / samplingPeriod;

        speed += change;
        position += speed * samplingPeriod;

        Publish(CurrentsProducing(trueCoulomb + trueInertia * acceleration + trueFriction * speed, position));
        ElapseSample();
    }

    ASSERT_TRUE(fired);
    ASSERT_TRUE(inertia.has_value());
    EXPECT_NEAR(inertia->Value(), trueInertia, trueInertia * 0.02f);
    EXPECT_LT(samples, 30000u);
}

TEST_F(MechanicalParametersIdentificationTest, a_run_lasts_at_least_two_dwell_periods_before_it_converges)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };

    std::size_t samplesAtCompletion = 0;
    bool fired = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto, auto)
        {
            fired = true;
        });

    for (std::size_t i = 0; i != 400000 && !fired; ++i)
    {
        PublishConsistentSample();
        ElapseSample();
        samplesAtCompletion = i + 1;
    }

    ASSERT_TRUE(fired);
    const auto dwellSamples = static_cast<std::size_t>(std::chrono::duration<float>(config.dwellTime).count() / samplingPeriod);
    EXPECT_GE(samplesAtCompletion, 2 * dwellSamples);
}

TEST_F(MechanicalParametersIdentificationTest, a_converged_run_ends_on_a_dwell_boundary_so_every_dwell_it_fits_spans_whole_turns)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.dwellTime = std::chrono::milliseconds{ 70 };

    std::size_t samplesAtCompletion = 0;
    bool fired = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto, auto)
        {
            fired = true;
        });

    for (std::size_t i = 0; i != 400000 && !fired; ++i)
    {
        PublishConsistentSample();
        ElapseSample();
        samplesAtCompletion = i + 1;
    }

    ASSERT_TRUE(fired);
    const auto dwellSamples = static_cast<std::size_t>(std::chrono::duration<float>(config.dwellTime).count() / samplingPeriod + 0.5f);
    constexpr std::size_t longestWindow = 256;
    EXPECT_LT(samplesAtCompletion % dwellSamples, longestWindow);
}

TEST_F(MechanicalParametersIdentificationTest, a_sample_above_the_current_envelope_ends_the_run_without_an_estimate)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 2.0f };

    std::optional<foc::NewtonMeterSecondPerRadian> friction = foc::NewtonMeterSecondPerRadian{ 99.0f };
    bool fired = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectPowerStageStoppedImmediately();
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto b, auto)
        {
            fired = true;
            friction = b;
        });

    AdvanceProfile();
    PublishCurrents(5.0f, -2.5f, -2.5f);
    ElapseTick();

    EXPECT_TRUE(fired);
    EXPECT_FALSE(friction.has_value());
    EXPECT_FALSE(observableMock.HasObserver());
}

TEST_F(MechanicalParametersIdentificationTest, a_current_between_the_supported_limit_and_its_margin_does_not_end_the_run)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 100.0f };

    const auto supported = driverMock.MaxCurrentSupported().Value();
    bool fired = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [&fired](auto, auto)
        {
            fired = true;
        });

    AdvanceProfile();
    PublishCurrents(supported * 1.8f, -supported * 0.9f, -supported * 0.9f);
    ElapseTick();

    EXPECT_FALSE(fired);
    EXPECT_TRUE(identification->IsRunning());

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, a_current_beyond_the_margin_ends_the_run_even_when_the_config_allows_more)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 100.0f };

    const auto supported = driverMock.MaxCurrentSupported().Value();
    bool fired = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectPowerStageStoppedImmediately();
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [&fired](auto, auto)
        {
            fired = true;
        });

    AdvanceProfile();
    PublishCurrents(supported * 2.2f, -supported * 1.1f, -supported * 1.1f);
    ElapseTick();

    EXPECT_TRUE(fired);
}

TEST_F(MechanicalParametersIdentificationTest, a_rotor_faster_than_the_speed_limit_ends_the_run_without_an_estimate)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxSpeed = foc::RadiansPerSecond{ 60.0f };

    std::optional<foc::NewtonMeterSecondSquared> inertia = foc::NewtonMeterSecondSquared{ 99.0f };
    bool fired = false;

    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([this]()
            {
                return foc::Radians{ position };
            }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectPowerStageStoppedImmediately();
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto, auto j)
        {
            fired = true;
            inertia = j;
        });

    for (std::size_t i = 0; i != 400; ++i)
    {
        position += 100.0f * samplingPeriod;
        PublishCurrents(0.1f, -0.05f, -0.05f);
    }
    ElapseTick();

    EXPECT_TRUE(fired);
    EXPECT_FALSE(inertia.has_value());
    EXPECT_FALSE(observableMock.HasObserver());
}

TEST_F(MechanicalParametersIdentificationTest, a_rotor_held_at_a_constant_speed_never_converges)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };

    bool fired = false;

    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([this]()
            {
                return foc::Radians{ position };
            }));
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto, auto)
        {
            fired = true;
        });

    for (std::size_t i = 0; i != 2000 && !fired; ++i)
    {
        position += 10.0f * samplingPeriod;
        PublishCurrents(0.5f, -0.25f, -0.25f);
        ElapseSample();
    }

    EXPECT_FALSE(fired);
    EXPECT_TRUE(observableMock.HasObserver());

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, a_coarse_encoder_at_a_steady_speed_stays_inside_the_speed_limit)
{
    constexpr float countsPerRevolution = 4000.0f;
    constexpr float countAngle = 2.0f * std::numbers::pi_v<float> / countsPerRevolution;
    constexpr float steadySpeed = 55.0f;

    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxSpeed = foc::RadiansPerSecond{ 60.0f };

    bool fired = false;

    EXPECT_CALL(encoderMock, Read())
        .WillRepeatedly(Invoke([this]()
            {
                return foc::Radians{ std::floor(position / countAngle) * countAngle };
            }));
    ExpectRunStarted();
    EXPECT_CALL(observableMock, StopPowerStage()).Times(AnyNumber());
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&](auto, auto)
        {
            fired = true;
        });

    for (std::size_t i = 0; i != 4000; ++i)
    {
        position += steadySpeed * samplingPeriod;
        PublishCurrents(0.5f, -0.25f, -0.25f);
        ElapseSample();
    }

    EXPECT_FALSE(fired);
    EXPECT_TRUE(observableMock.HasObserver());

    ExpectDriveReleased();
    identification->Abort();
}

TEST(MechanicalEstimatePolicyTest, a_friction_within_the_estimator_resolution_below_zero_settles_to_zero)
{
    EXPECT_EQ(services::SettledFriction(-2.5e-5f), 0.0f);
    EXPECT_TRUE(services::IsPlausibleMechanics(3.0e-6f, services::SettledFriction(-2.5e-5f)));
}

TEST(MechanicalEstimatePolicyTest, a_clearly_negative_friction_stays_implausible)
{
    EXPECT_EQ(services::SettledFriction(-5.0e-4f), -5.0e-4f);
    EXPECT_FALSE(services::IsPlausibleMechanics(3.0e-6f, services::SettledFriction(-5.0e-4f)));
}

TEST(MechanicalEstimatePolicyTest, inertia_estimates_within_the_tolerance_agree)
{
    EXPECT_TRUE(services::EstimatesAgree(12.0e-6f, 13.0e-6f));
    EXPECT_TRUE(services::EstimatesAgree(13.0e-6f, 12.0e-6f));
}

TEST(MechanicalEstimatePolicyTest, a_tenfold_outlier_does_not_agree_with_the_rotor)
{
    EXPECT_FALSE(services::EstimatesAgree(1.2e-6f, 12.0e-6f));
    EXPECT_FALSE(services::EstimatesAgree(12.0e-6f, 1.2e-6f));
}

TEST(MechanicalEstimatePolicyTest, a_positive_friction_is_untouched)
{
    EXPECT_EQ(services::SettledFriction(2.0e-5f), 2.0e-5f);
}

TEST_F(MechanicalParametersIdentificationTest, a_config_without_a_finite_speed_limit_is_rejected_immediately)
{
    auto config = DefaultConfig();
    config.maxSpeed = foc::RadiansPerSecond{ std::numeric_limits<float>::infinity() };

    bool fired = false;

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&fired](auto friction, auto inertia)
        {
            fired = true;
            EXPECT_FALSE(friction.has_value());
            EXPECT_FALSE(inertia.has_value());
        });

    EXPECT_TRUE(fired);
    EXPECT_FALSE(identification->IsRunning());
}

TEST_F(MechanicalParametersIdentificationTest, an_envelope_violation_stops_the_power_stage_before_the_dispatcher_runs)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 2.0f };

    bool powerStageStopped = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    EXPECT_CALL(observableMock, StopPowerStage())
        .WillOnce(Invoke([&powerStageStopped]()
            {
                powerStageStopped = true;
            }));

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [](auto, auto) {});

    AdvanceProfile();
    PublishCurrents(5.0f, -2.5f, -2.5f);

    EXPECT_TRUE(powerStageStopped);
    EXPECT_TRUE(observableMock.HasObserver());

    ExpectDriveReleased();
    ElapseTick();

    EXPECT_FALSE(observableMock.HasObserver());
}

TEST_F(MechanicalParametersIdentificationTest, a_sample_outside_the_envelope_invalidates_an_estimate_that_has_already_converged)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 4.0f };

    struct Outcome
    {
        bool fired = false;
        std::optional<foc::NewtonMeterSecondPerRadian> friction;
        std::optional<foc::NewtonMeterSecondSquared> inertia;
    } outcome;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    EXPECT_CALL(observableMock, StopPowerStage());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config,
        [&outcome](auto b, auto j)
        {
            outcome.fired = true;
            outcome.friction = b;
            outcome.inertia = j;
        });

    for (std::size_t i = 0; i != 400000 && !identification->HasConverged(); ++i)
    {
        PublishConsistentSample();
        ElapseSample();
    }

    ASSERT_TRUE(identification->HasConverged());
    EXPECT_FALSE(outcome.fired);

    AdvanceProfile();
    PublishCurrents(9.0f, -4.5f, -4.5f);
    ElapseTick();

    ASSERT_TRUE(outcome.fired);
    EXPECT_FALSE(outcome.inertia.has_value());
    EXPECT_FALSE(outcome.friction.has_value());
}

TEST_F(MechanicalParametersIdentificationTest, an_outcome_and_windows_left_by_an_aborted_run_do_not_reach_the_run_started_after_it)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };
    config.maxCurrent = foc::Ampere{ 4.0f };

    bool firstFired = false;
    bool secondFired = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [&firstFired](auto, auto)
        {
            firstFired = true;
        });

    for (std::size_t i = 0; i != 4000; ++i)
        PublishConsistentSample();

    EXPECT_CALL(observableMock, StopPowerStage());
    AdvanceProfile();
    PublishCurrents(9.0f, -4.5f, -4.5f);

    ExpectDriveReleased();
    identification->Abort();

    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [&secondFired](auto, auto)
        {
            secondFired = true;
        });

    ElapseTick();

    EXPECT_FALSE(firstFired);
    EXPECT_FALSE(secondFired);
    EXPECT_TRUE(identification->IsRunning());
    EXPECT_FALSE(identification->HasConverged());

    ExpectDriveReleased();
    identification->Abort();
}

TEST_F(MechanicalParametersIdentificationTest, windows_the_event_loop_does_not_fit_in_time_end_the_run_without_an_estimate)
{
    auto config = DefaultConfig();
    config.timeout = std::chrono::seconds{ 60 };

    bool fired = false;
    bool estimated = false;

    GivenEncoderFollowsTheProfile();
    ExpectRunStarted();
    EXPECT_CALL(controllerMock, CommandSpeed(_)).Times(AnyNumber());
    ExpectDriveReleased();

    identification->EstimateFrictionAndInertia(foc::NewtonMeter{ torqueConstant }, 7, config, [&fired, &estimated](auto b, auto j)
        {
            fired = true;
            estimated = b.has_value() && j.has_value();
        });

    for (std::size_t i = 0; i != 200000; ++i)
        PublishConsistentSample();

    EXPECT_FALSE(fired);
    ElapseTick();

    EXPECT_TRUE(fired);
    EXPECT_FALSE(estimated);
}
