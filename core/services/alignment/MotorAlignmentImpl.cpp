#include "core/services/alignment/MotorAlignmentImpl.hpp"
#include "core/services/electrical_system_ident/NormalizedDutyCycles.hpp"
#include "core/services/injection_current_limit/InjectionCurrentLimit.hpp"
#include "infra/event/EventDispatcherWithWeakPtr.hpp"
#include "numerical/math/AngleUtilities.hpp"
#include "numerical/math/FastTrigonometry.hpp"
#include "numerical/math/Math.hpp"
#include <algorithm>
#include <cmath>

namespace services
{
    MotorAlignmentImpl::MotorAlignmentImpl(drivers::ThreePhaseInverter& driver, drivers::Encoder& encoder)
        : driver(driver)
        , encoder(encoder)
    {
    }

    void MotorAlignmentImpl::ForceAlignment(std::size_t polePairs, const AlignmentConfig& config, const infra::Function<void(std::optional<foc::Radians>)>& onDone)
    {
        if (onAlignmentDone)
        {
            onDone(std::nullopt);
            return;
        }

        this->polePairs = polePairs;
        alignmentConfig = config;
        ++run;
        finishing = false;
        currentSampleIndex = 0;
        consecutiveSettledSamples = 0;
        settledSums = {};
        failure = Failure::none;
        startingCurrents = {};
        hold = {};
        hold.first = config.followStep.has_value();
        previousPosition = encoder.Read();
        onAlignmentDone = onDone;

        timeoutTimer.Start(config.timeout, [this]()
            {
                FailToConverge();
            });

        ApplyAlignmentVoltage();
    }

    void MotorAlignmentImpl::ApplyAlignmentVoltage()
    {
        driver.Stop();
        OutputVector(hold.first ? alignmentAngle + alignmentConfig.followStep->Value() : alignmentAngle);

        driver.PhaseCurrentsReady(alignmentConfig.samplingFrequency, [this](auto currents)
            {
                if (!onAlignmentDone || finishing)
                    return;

                if (ExceedsInjectionLimit(currents, driver.MaxCurrentSupported()))
                {
                    Finish(std::nullopt);
                    return;
                }

                currentSampleIndex++;

                if (currentSampleIndex >= alignmentConfig.maxSamples)
                    EndUnsettledHold();
                else
                    ProcessPosition(currents);
            });
    }

    void MotorAlignmentImpl::OutputVector(float electricalAngle)
    {
        auto voltage = foc::DutyFraction(alignmentConfig.testVoltage);

        driver.ThreePhasePwmOutput(detail::NormalizedDutyCycles(
            transforms.Inverse(foc::RotatingFrame{ voltage, 0.0f }, math::FastCosine(electricalAngle), math::FastSine(electricalAngle))));
    }

    void MotorAlignmentImpl::ProcessPosition(const foc::PhaseCurrents& currents)
    {
        auto currentPosition = encoder.Read();
        auto positionChange = math::Abs(math::WrapToPi((currentPosition - previousPosition).Value()));
        previousPosition = currentPosition;
        ++hold.samples;

        if (CountsSettlement())
        {
            hold.sums.Add(currents);
            ++hold.summed;
        }

        if (!hold.unsettled)
            DetectSettlement(positionChange, currents);
        else if (hold.summed >= alignmentConfig.settledCount)
            EndUnsettledHold();
    }

    void MotorAlignmentImpl::DetectSettlement(float positionChange, const foc::PhaseCurrents& currents)
    {
        if (positionChange < alignmentConfig.settledThreshold.Value() && CountsSettlement())
        {
            consecutiveSettledSamples++;
            settledSums.Add(currents);

            if (consecutiveSettledSamples >= alignmentConfig.settledCount)
                Settle();
        }
        else
        {
            consecutiveSettledSamples = 0;
            settledSums = {};
        }
    }

    bool MotorAlignmentImpl::CountsSettlement() const
    {
        return hold.first || !alignmentConfig.followStep.has_value() || hold.samples > alignmentConfig.followDwell;
    }

    void MotorAlignmentImpl::PhaseValues::Add(const foc::PhaseCurrents& currents)
    {
        a += currents.a.Value();
        b += currents.b.Value();
        c += currents.c.Value();
    }

    // An open phase leaves nothing to damp the rotor, so its currents are judged even when it never settles
    void MotorAlignmentImpl::EndUnsettledHold()
    {
        settledSums = hold.sums;
        consecutiveSettledSamples = hold.summed;
        hold.unsettled = true;
        Settle();
    }

    void MotorAlignmentImpl::Settle()
    {
        if (hold.first)
        {
            BeginFinalHold();
            return;
        }

        finishing = true;
        settledEndSample = currentSampleIndex;

        infra::EventDispatcherWithWeakPtr::Instance().Schedule(
            [settledRun = run](const infra::SharedPtr<MotorAlignmentImpl>& self)
            {
                if (self->run == settledRun && self->onAlignmentDone)
                    self->Decide();
            },
            WeakFromThis());
    }

    void MotorAlignmentImpl::Decide()
    {
        if (consecutiveSettledSamples != 0 && CarriesNoCurrent())
            failure = Failure::phaseMissing;
        else if (!hold.unsettled && alignmentConfig.followStep.has_value() && !FollowedField())
            failure = Failure::encoderNotFollowing;
        else if (!hold.unsettled)
        {
            CalculateAlignmentOffset();
            return;
        }

        driver.Stop();
        Complete(std::nullopt);
    }

    void MotorAlignmentImpl::BeginFinalHold()
    {
        hold.first = false;
        hold.firstPosition = previousPosition;
        const auto held = static_cast<float>(std::max<std::size_t>(consecutiveSettledSamples, 1));
        startingCurrents = { settledSums.a / held, settledSums.b / held, settledSums.c / held };
        currentSampleIndex = 0;
        hold.samples = 0;
        hold.sums = {};
        hold.summed = 0;
        consecutiveSettledSamples = 0;
        settledSums = {};
        OutputVector(alignmentAngle);
    }

    bool MotorAlignmentImpl::FollowedField() const
    {
        const auto travel = math::WrapToPi((previousPosition - hold.firstPosition).Value());
        const auto expected = -alignmentConfig.followStep->Value() / static_cast<float>(std::max<std::size_t>(polePairs, 1));
        const auto ratio = travel / expected;

        return ratio >= minimumFollow && ratio <= maximumFollow;
    }

    bool MotorAlignmentImpl::CarriesNoCurrent() const
    {
        const auto samples = static_cast<float>(consecutiveSettledSamples);
        const auto a = settledSums.a / samples;
        const auto b = settledSums.b / samples;
        const auto c = settledSums.c / samples;
        const auto finalCurrent = ExpectedPhaseACurrent();

        if (!finalCurrent.has_value())
        {
            const auto floor = missingFraction * 0.5f * math::Abs(a);
            return math::Abs(b) < floor || math::Abs(c) < floor;
        }

        const auto risen = SettledShareOfFinalCurrent();

        return Missing(a, *finalCurrent, startingCurrents.a, risen) ||
               Missing(b, -0.5f * *finalCurrent, startingCurrents.b, risen) ||
               Missing(c, -0.5f * *finalCurrent, startingCurrents.c, risen);
    }

    bool MotorAlignmentImpl::Missing(float measured, float finalCurrent, float starting, float risen) const
    {
        const auto expected = finalCurrent * risen + starting * (1.0f - risen);
        const auto crossing = starting * finalCurrent < 0.0f;

        if (crossing && math::Abs(expected) < missingFraction * math::Abs(finalCurrent))
            return false;

        return math::Abs(measured) < missingFraction * math::Abs(expected);
    }

    std::optional<float> MotorAlignmentImpl::ExpectedPhaseACurrent() const
    {
        const auto resistance = alignmentConfig.phaseResistance.Value();
        const auto bus = alignmentConfig.busVoltage.Value();

        if (resistance <= 0.0f || bus <= 0.0f)
            return std::nullopt;

        return 0.5f * foc::DutyFraction(alignmentConfig.testVoltage) * bus / resistance;
    }

    float MotorAlignmentImpl::SettledShareOfFinalCurrent() const
    {
        const auto resistance = alignmentConfig.phaseResistance.Value();
        const auto inductance = alignmentConfig.phaseInductance.Value();
        const auto sampleRate = static_cast<float>(alignmentConfig.samplingFrequency.Value());

        if (resistance <= 0.0f || inductance <= 0.0f || sampleRate <= 0.0f || consecutiveSettledSamples == 0)
            return 1.0f;

        const auto samplesPerTimeConstant = sampleRate * inductance / resistance;
        const auto firstSample = settledEndSample + 1 - consecutiveSettledSamples;
        float share = 0.0f;

        for (auto sample = firstSample; sample <= settledEndSample; ++sample)
            share += 1.0f - math::Exp(-static_cast<float>(sample) / samplesPerTimeConstant);

        return share / static_cast<float>(consecutiveSettledSamples);
    }

    void MotorAlignmentImpl::CalculateAlignmentOffset()
    {
        alignedPosition = encoder.Read();
        encoder.SetZero();
        driver.Stop();
        Complete(std::make_optional<foc::Radians>(alignedPosition));
    }

    void MotorAlignmentImpl::FailToConverge()
    {
        if (finishing)
            return;

        driver.Stop();
        Complete(std::nullopt);
    }

    void MotorAlignmentImpl::Finish(std::optional<foc::Radians> result)
    {
        driver.Stop();
        outcome = result;
        finishing = true;

        infra::EventDispatcherWithWeakPtr::Instance().Schedule(
            [finishingRun = run](const infra::SharedPtr<MotorAlignmentImpl>& self)
            {
                if (self->run != finishingRun)
                    return;

                self->Complete(self->outcome);
            },
            WeakFromThis());
    }

    void MotorAlignmentImpl::Complete(std::optional<foc::Radians> result)
    {
        timeoutTimer.Cancel();

        if (onAlignmentDone)
            onAlignmentDone(result);
    }

    MotorAlignment::Failure MotorAlignmentImpl::LastFailure() const
    {
        return failure;
    }

    void MotorAlignmentImpl::Abort()
    {
        if (!onAlignmentDone)
            return;

        timeoutTimer.Cancel();
        driver.Stop();
        onAlignmentDone = nullptr;
    }
}
