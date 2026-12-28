#pragma once

#include "core/platform_abstraction/PlatformFactory.hpp"
#include "numerical/math/CompilerOptimizations.hpp"

namespace application
{
    // Called from the control interrupt and from the event loop.
    template<class PowerStage>
    class PowerStageTrip
    {
    public:
        using Reason = PlatformFactory::BoardProtectionReason;

        explicit PowerStageTrip(PowerStage& powerStage);

        OPTIMIZE_FOR_SPEED bool MayDrive();
        // A command enables the outputs again, also when a trip came during it.
        OPTIMIZE_FOR_SPEED void OutputsEnabled();
        OPTIMIZE_FOR_SPEED bool Tripped() const;
        OPTIMIZE_FOR_SPEED bool Driven() const;

        OPTIMIZE_FOR_SPEED bool ReportHardwareTrip();
        void Trip(Reason reason);
        void TripWithoutReport();
        void Stopped();
        void Reconfigured();
        bool HardwareTripHolds();

    private:
        bool BeginDrive();

        PowerStage& powerStage;
        volatile bool tripped{ false };
        volatile bool reported{ false };
        volatile bool driven{ false };
    };

    template<class PowerStage>
    PowerStageTrip<PowerStage>::PowerStageTrip(PowerStage& powerStage)
        : powerStage(powerStage)
    {}

    template<class PowerStage>
    OPTIMIZE_FOR_SPEED bool PowerStageTrip<PowerStage>::MayDrive()
    {
        if (tripped)
            return false;

        return driven ? !powerStage.HardwareTripLatched() : BeginDrive();
    }

    template<class PowerStage>
    OPTIMIZE_FOR_SPEED void PowerStageTrip<PowerStage>::OutputsEnabled()
    {
        if (tripped || powerStage.HardwareTripLatched())
            powerStage.CutOutputs();
    }

    template<class PowerStage>
    OPTIMIZE_FOR_SPEED bool PowerStageTrip<PowerStage>::Tripped() const
    {
        return tripped;
    }

    template<class PowerStage>
    OPTIMIZE_FOR_SPEED bool PowerStageTrip<PowerStage>::Driven() const
    {
        return driven;
    }

    template<class PowerStage>
    OPTIMIZE_FOR_SPEED bool PowerStageTrip<PowerStage>::ReportHardwareTrip()
    {
        if (!powerStage.HardwareTripLatched())
            return false;

        Trip(powerStage.TripReason());
        return true;
    }

    template<class PowerStage>
    void PowerStageTrip<PowerStage>::Trip(Reason reason)
    {
        powerStage.CutOutputs();

        if (reported)
            return;

        tripped = true;
        reported = true;
        powerStage.Report(reason);
    }

    template<class PowerStage>
    void PowerStageTrip<PowerStage>::TripWithoutReport()
    {
        tripped = true;
        powerStage.CutOutputs();
    }

    template<class PowerStage>
    void PowerStageTrip<PowerStage>::Stopped()
    {
        if (driven)
            ReportHardwareTrip();

        driven = false;

        powerStage.ClearHardwareTrip();
        tripped = false;
        reported = false;
    }

    template<class PowerStage>
    void PowerStageTrip<PowerStage>::Reconfigured()
    {
        driven = false;
        powerStage.ClearHardwareTrip();
    }

    template<class PowerStage>
    bool PowerStageTrip<PowerStage>::HardwareTripHolds()
    {
        // The stop cannot clear a latch whose condition still held then
        if (!driven)
            powerStage.ClearHardwareTrip();

        return powerStage.HardwareTripLatched();
    }

    // A trip that came and went while the bridge was stopped is stale; one whose condition holds latches again
    template<class PowerStage>
    bool PowerStageTrip<PowerStage>::BeginDrive()
    {
        powerStage.ClearHardwareTrip();

        if (ReportHardwareTrip())
            return false;

        driven = true;
        return true;
    }
}
