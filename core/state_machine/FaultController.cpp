#include "core/state_machine/FaultController.hpp"
#include "infra/util/ReallyAssert.hpp"

namespace application
{
    void FaultController::Register(
        state_machine::FaultNotifier& notifier,
        const infra::Function<void(state_machine::FaultCode)>& onImmediate,
        const infra::Function<void(state_machine::FaultCode)>& onDeferred)
    {
        registeredNotifier = &notifier;
        notifier.Register(onImmediate, onDeferred);
    }

    void FaultController::Unregister()
    {
        if (registeredNotifier != nullptr)
        {
            registeredNotifier->Unregister();
            registeredNotifier = nullptr;
        }

        conditionPollTimer.reset();
        cleanRunTimer.reset();
    }

    bool FaultController::IsRunPermitted() const
    {
        return registeredNotifier == nullptr || registeredNotifier->IsRunPermitted();
    }

    void FaultController::LatchFromInterrupt(state_machine::FaultCode code)
    {
        really_assert(code != state_machine::FaultCode::none);

        auto noneYet = state_machine::FaultCode::none;
        pendingCode.compare_exchange_strong(noneYet, code);
        faultLatched = true;
    }

    std::optional<state_machine::FaultCode> FaultController::TakePendingFault()
    {
        const auto code = pendingCode.exchange(state_machine::FaultCode::none);
        if (code == state_machine::FaultCode::none)
            return std::nullopt;

        return code;
    }

    void FaultController::EnterFault()
    {
        cleanRunTimer.reset();
        faultLatched = true;
        faultRecorded = true;
        lastCondition = state_machine::FaultConditionState::unknown;
        conditionClearSince = std::nullopt;

        conditionPollTimer.emplace(conditionPollInterval, [this]()
            {
                SampleCondition();
            });
    }

    void FaultController::SampleCondition()
    {
        const auto sampled = registeredNotifier != nullptr ? registeredNotifier->ConditionState() : state_machine::FaultConditionState::unknown;

        if (sampled == state_machine::FaultConditionState::asserted)
            conditionClearSince = std::nullopt;
        else if (sampled == state_machine::FaultConditionState::clear && lastCondition != state_machine::FaultConditionState::clear)
            conditionClearSince = infra::Now();

        lastCondition = sampled;
    }

    state_machine::FaultConditionState FaultController::ConditionState() const
    {
        return lastCondition;
    }

    ClearRefusal FaultController::EvaluateClear() const
    {
        if (lastCondition == state_machine::FaultConditionState::asserted)
            return ClearRefusal::conditionAsserted;

        if (lastCondition == state_machine::FaultConditionState::clear && (!conditionClearSince.has_value() || infra::Now() - *conditionClearSince < conditionDwell))
            return ClearRefusal::dwellNotElapsed;

        if (consecutiveFaultClears >= maxConsecutiveFaultClears)
            return ClearRefusal::retryLimitReached;

        return ClearRefusal::none;
    }

    bool FaultController::CanClear() const
    {
        return EvaluateClear() == ClearRefusal::none;
    }

    void FaultController::Clear()
    {
        really_assert(consecutiveFaultClears < maxConsecutiveFaultClears);

        ++consecutiveFaultClears;
        faultLatched = false;
        faultRecorded = false;
        conditionPollTimer.reset();
        conditionClearSince = std::nullopt;
        lastCondition = state_machine::FaultConditionState::unknown;
    }

    bool FaultController::TryClear()
    {
        if (!CanClear())
            return false;

        Clear();
        return true;
    }

    void FaultController::ResetClearCount()
    {
        consecutiveFaultClears = 0;
    }

    void FaultController::StartCleanRun()
    {
        cleanRunTimer.emplace(cleanRunDuration, [this]()
            {
                ResetClearCount();
            });
    }

    void FaultController::StopCleanRun()
    {
        cleanRunTimer.reset();
    }

    bool FaultController::IsLatched() const
    {
        return faultLatched;
    }

    bool FaultController::IsRecorded() const
    {
        return faultRecorded;
    }

    bool FaultController::IsPending() const
    {
        return pendingCode.load() != state_machine::FaultCode::none;
    }
}
