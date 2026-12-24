#pragma once

#include "core/foc/interfaces/Execution.hpp"
#include "core/foc/interfaces/Foc.hpp"
#include "core/platform_abstraction/interfaces/Drivers.hpp"
#include "infra/util/HotSwapFunction.hpp"
#include "numerical/math/CompilerOptimizations.hpp"

namespace foc
{
    template<typename FocImpl>
    class Runner
        : public PhaseCurrentsObservable
    {
    public:
        Runner(drivers::ThreePhaseInverter& inverter, drivers::Encoder& encoder, FocImpl& foc);
        ~Runner();

        Runner(const Runner&) = delete;
        Runner& operator=(const Runner&) = delete;
        Runner(Runner&&) = delete;
        Runner& operator=(Runner&&) = delete;

        void Enable();
        void Disable();

        void RegisterPhaseCurrentsObserver(const infra::Function<void(const PhaseCurrents& phases, Ampere quadratureCurrent, Radians mechanicalAngle)>& observer) override;
        void UnregisterPhaseCurrentsObserver() override;
        void StopPowerStage() override;

    private:
        void RegisterPhaseCurrents();
        void ReleasePhaseCurrents();
        void OnPhaseCurrents(const PhaseCurrents& currentPhases);

        drivers::ThreePhaseInverter& inverter;
        drivers::Encoder& encoder;
        FocImpl& foc;
        // The control interrupt tests only the slot; the observer is replaced while the slot is clear.
        infra::HotSwapFunction<void(const PhaseCurrents& phases, const Radians& mechanicalAngle)> observerSlot;
        infra::Function<void(const PhaseCurrents& phases, Ampere quadratureCurrent, Radians mechanicalAngle)> phaseCurrentsObserver;
        volatile bool stopRequested{ false };
    };

    template<typename FocImpl>
    Runner<FocImpl>::Runner(drivers::ThreePhaseInverter& inverter, drivers::Encoder& encoder, FocImpl& foc)
        : inverter{ inverter }
        , encoder{ encoder }
        , foc{ foc }
    {}

    template<typename FocImpl>
    Runner<FocImpl>::~Runner()
    {
        Disable();
    }

    template<typename FocImpl>
    void Runner<FocImpl>::Enable()
    {
        stopRequested = false;

        ReleasePhaseCurrents();
        foc.Enable();

        if (stopRequested)
        {
            Disable();
            return;
        }

        inverter.Start();

        if (stopRequested)
        {
            Disable();
            return;
        }

        RegisterPhaseCurrents();

        if (stopRequested)
            Disable();
    }

    template<typename FocImpl>
    void Runner<FocImpl>::Disable()
    {
        stopRequested = true;
        ReleasePhaseCurrents();
        inverter.Stop();
        foc.Disable();
    }

    template<typename FocImpl>
    void Runner<FocImpl>::RegisterPhaseCurrentsObserver(const infra::Function<void(const PhaseCurrents& phases, Ampere quadratureCurrent, Radians mechanicalAngle)>& observer)
    {
        observerSlot.Clear();
        phaseCurrentsObserver = observer;
        observerSlot.Set([this](const PhaseCurrents& phases, const Radians& mechanicalAngle)
            {
                phaseCurrentsObserver(phases, foc.MeasuredQuadratureCurrent(), mechanicalAngle);
            });
    }

    template<typename FocImpl>
    void Runner<FocImpl>::UnregisterPhaseCurrentsObserver()
    {
        observerSlot.Clear();
    }

    template<typename FocImpl>
    void Runner<FocImpl>::StopPowerStage()
    {
        stopRequested = true;
        inverter.Stop();
    }

    template<typename FocImpl>
    void Runner<FocImpl>::RegisterPhaseCurrents()
    {
        inverter.PhaseCurrentsReady(inverter.BaseFrequency(), [this](auto currentPhases)
            {
                OnPhaseCurrents(currentPhases);
            });
    }

    template<typename FocImpl>
    void Runner<FocImpl>::ReleasePhaseCurrents()
    {
        inverter.PhaseCurrentsReady(inverter.BaseFrequency(), [](auto) {});
    }

    template<typename FocImpl>
    OPTIMIZE_FOR_SPEED void Runner<FocImpl>::OnPhaseCurrents(const PhaseCurrents& currentPhases)
    {
        if (stopRequested)
            return;

        auto position = encoder.Read();
        inverter.ThreePhasePwmOutput(foc.Calculate(currentPhases, position));

        observerSlot(currentPhases, position);
    }
}
