#include "core/state_machine/PlatformFaultNotifier.hpp"
#include "infra/event/EventDispatcherWithWeakPtr.hpp"

namespace state_machine
{
    PlatformFaultNotifier::PlatformFaultNotifier(application::PlatformFactory& platform)
        : platform(platform)
    {
        platform.RegisterBoardProtection([this](application::PlatformFactory::BoardProtectionReason reason)
            {
                Notify(ToFaultCode(reason));
            });
    }

    void PlatformFaultNotifier::Notify(FaultCode code)
    {
        if (onFaultImmediate != nullptr)
            onFaultImmediate(code);

        infra::EventDispatcherWithWeakPtr::Instance().Schedule(
            [code](const infra::SharedPtr<PlatformFaultNotifier>& self)
            {
                if (self->onFaultDeferred != nullptr)
                    self->onFaultDeferred(code);
            },
            WeakFromThis());
    }

    void PlatformFaultNotifier::Raise(FaultCode code)
    {
        Notify(code);
    }

    void PlatformFaultNotifier::Register(const infra::Function<void(FaultCode)>& onImmediate, const infra::Function<void(FaultCode)>& onDeferred)
    {
        onFaultImmediate = onImmediate;
        onFaultDeferred = onDeferred;

        platform.CanBus().SetOnError([this](services::CanBusError error)
            {
                if (error == services::CanBusError::busOff)
                    Notify(FaultCode::hardwareFault);
            });
    }

    void PlatformFaultNotifier::Unregister()
    {
        onFaultImmediate = nullptr;
        onFaultDeferred = nullptr;
    }

    FaultConditionState PlatformFaultNotifier::ConditionState()
    {
        switch (platform.BoardProtectionStatus())
        {
            case application::PlatformFactory::BoardProtectionState::clear:
                return FaultConditionState::clear;
            case application::PlatformFactory::BoardProtectionState::asserted:
                return FaultConditionState::asserted;
            default:
                return FaultConditionState::unknown;
        }
    }

    bool PlatformFaultNotifier::IsRunPermitted()
    {
        const auto interlock = platform.Interlock();
        if (!interlock)
            return true;

        const auto& inputs = interlock->get();
        return inputs.EnableInput() != drivers::InterlockInputState::low && inputs.ExternalFaultInput() != drivers::InterlockInputState::low;
    }

    FaultCode PlatformFaultNotifier::ToFaultCode(application::PlatformFactory::BoardProtectionReason reason)
    {
        switch (reason)
        {
            case application::PlatformFactory::BoardProtectionReason::overCurrent:
                return FaultCode::overcurrent;
            case application::PlatformFactory::BoardProtectionReason::overVoltage:
                return FaultCode::overvoltage;
            case application::PlatformFactory::BoardProtectionReason::underVoltage:
                return FaultCode::undervoltage;
            case application::PlatformFactory::BoardProtectionReason::overTemperature:
                return FaultCode::overtemperature;
            case application::PlatformFactory::BoardProtectionReason::externalFault:
                return FaultCode::externalFault;
        }

        return FaultCode::hardwareFault;
    }
}
