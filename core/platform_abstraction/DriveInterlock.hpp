#pragma once

#include "core/platform_abstraction/PlatformFactory.hpp"
#include "core/platform_abstraction/interfaces/Drivers.hpp"
#include "infra/event/EventDispatcher.hpp"
#include "numerical/math/CompilerOptimizations.hpp"
#include <cstdint>

namespace application
{
    template<class Levels>
    class DriveInterlock
        : public drivers::InterlockInputs
    {
    public:
        // One disturbed sample does not stop the drive
        static constexpr uint8_t samplesToTrip{ 2 };

        explicit DriveInterlock(const Levels& levels);

        // Called from the control interrupt
        template<class Trip>
        OPTIMIZE_FOR_SPEED void Supervise(Trip& trip);

        void Use(drivers::InterlockUse use) override;
        drivers::InterlockInputState EnableInput() const override;
        drivers::InterlockInputState ExternalFaultInput() const override;
        void OnEnableLost(const infra::Function<void()>& onLost) override;

    private:
        static bool HeldLow(bool used, bool high, uint8_t& lowSamples);
        static drivers::InterlockInputState StateOf(bool used, bool high);
        void RequestStop();

        const Levels& levels;
        // Written by the event loop, read by the control interrupt
        volatile bool enableUsed{ true };
        volatile bool externalFaultUsed{ false };
        uint8_t enableLowSamples{ 0 };
        uint8_t externalFaultLowSamples{ 0 };
        infra::Function<void()> onEnableLost;
    };

    ////    Implementation    ////

    template<class Levels>
    DriveInterlock<Levels>::DriveInterlock(const Levels& levels)
        : levels{ levels }
    {}

    template<class Levels>
    template<class Trip>
    OPTIMIZE_FOR_SPEED void DriveInterlock<Levels>::Supervise(Trip& trip)
    {
        if (!trip.Driven())
        {
            enableLowSamples = 0;
            externalFaultLowSamples = 0;
            return;
        }

        const auto enableLost = HeldLow(enableUsed, levels.EnableHigh(), enableLowSamples);

        if (HeldLow(externalFaultUsed, levels.ExternalFaultHigh(), externalFaultLowSamples))
            trip.Trip(PlatformFactory::BoardProtectionReason::externalFault);
        else if (enableLost && !trip.Tripped())
        {
            trip.TripWithoutReport();
            RequestStop();
        }
    }

    template<class Levels>
    void DriveInterlock<Levels>::Use(drivers::InterlockUse use)
    {
        enableUsed = use.enable;
        externalFaultUsed = use.externalFault;
    }

    template<class Levels>
    drivers::InterlockInputState DriveInterlock<Levels>::EnableInput() const
    {
        return StateOf(enableUsed, levels.EnableHigh());
    }

    template<class Levels>
    drivers::InterlockInputState DriveInterlock<Levels>::ExternalFaultInput() const
    {
        return StateOf(externalFaultUsed, levels.ExternalFaultHigh());
    }

    template<class Levels>
    void DriveInterlock<Levels>::OnEnableLost(const infra::Function<void()>& onLost)
    {
        onEnableLost = onLost;
    }

    template<class Levels>
    bool DriveInterlock<Levels>::HeldLow(bool used, bool high, uint8_t& lowSamples)
    {
        if (!used || high)
        {
            lowSamples = 0;
            return false;
        }

        if (lowSamples != samplesToTrip)
            ++lowSamples;

        return lowSamples == samplesToTrip;
    }

    template<class Levels>
    drivers::InterlockInputState DriveInterlock<Levels>::StateOf(bool used, bool high)
    {
        if (!used)
            return drivers::InterlockInputState::notUsed;

        return high ? drivers::InterlockInputState::high : drivers::InterlockInputState::low;
    }

    template<class Levels>
    void DriveInterlock<Levels>::RequestStop()
    {
        infra::EventDispatcher::Instance().Schedule([this]()
            {
                if (onEnableLost)
                    onEnableLost();
            });
    }
}
