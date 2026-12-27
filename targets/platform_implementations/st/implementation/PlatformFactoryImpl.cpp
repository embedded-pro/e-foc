#include "targets/platform_implementations/st/implementation/PlatformFactoryImpl.hpp"
#include "core/platform_abstraction/BoardProtection.hpp"
#include "generated/Boards.hpp"
#include "generated/stm32fxxx/PinoutTableDefault.hpp"
#include "infra/event/EventDispatcher.hpp"
#include "services/tracer/GlobalTracer.hpp"
#include "targets/platform_implementations/error_handling_cortex_m/CutPowerStage.hpp"
#include "targets/platform_implementations/error_handling_cortex_m/PersistentFaultData.hpp"
#include DEVICE_HEADER
#include "stm32g4xx_ll_tim.h"
#include <cmath>

namespace
{
    application::ResetCause ReadAndClearResetCause()
    {
        const uint32_t csr = RCC->CSR;
        RCC->CSR |= RCC_CSR_RMVF;

        if (csr & RCC_CSR_SFTRSTF)
            return application::ResetCause::software;
        if (csr & (RCC_CSR_IWDGRSTF | RCC_CSR_WWDGRSTF))
            return application::ResetCause::watchdog;
        if (csr & RCC_CSR_BORRSTF)
            return application::ResetCause::powerUp;
        if (csr & RCC_CSR_PINRSTF)
            return application::ResetCause::hardware;
        return application::ResetCause::powerUp;
    }
}

namespace application
{
    namespace
    {
        constexpr std::array<uint32_t, 5> toSamplingTime{ {
            ADC_SAMPLETIME_12CYCLES_5,
            ADC_SAMPLETIME_47CYCLES_5,
            ADC_SAMPLETIME_92CYCLES_5,
            ADC_SAMPLETIME_247CYCLES_5,
            ADC_SAMPLETIME_640CYCLES_5,
        } };

        constexpr float adcToAmpereSlope = BoardCharacteristics::AdcToAmpereSlope(Peripheral::adcReferenceVoltage, Peripheral::adcResolution);
        constexpr float adcToAmpereOffset = BoardCharacteristics::AdcToAmpereOffset(Peripheral::adcReferenceVoltage);
        constexpr float adcToVoltsFactor = BoardCharacteristics::AdcToVoltsFactor(Peripheral::adcReferenceVoltage, Peripheral::adcResolution);

        constexpr std::array<hal::PwmStmBase::BreakSource, 1> overCurrentBreakSources{ { { hal::PwmStmBase::BreakSource::Peripheral::comparator, Peripheral::OvercurrentComparatorIndex } } };

        constexpr uint32_t eepromI2cTiming{ 0xf0d42c35 };

        BoardProtectionLimits ProtectionLimits()
        {
            return { foc::Volts{ Peripheral::overvoltageThresholdVolts }, foc::Volts{ Peripheral::undervoltageThresholdVolts } };
        }

        hal::SynchronousAdcStm::Config PowerSupplyAdcConfig()
        {
            hal::SynchronousAdcStm::Config config;
            config.samplingTime = ADC_SAMPLETIME_247CYCLES_5;
            config.oversampling = hal::SynchronousAdcStm::Oversampling::x8;
            return config;
        }

        hal::I2cStm::Config EepromI2cConfig()
        {
            hal::I2cStm::Config config;
            config.timing = eepromI2cTiming;
            return config;
        }

        hal::UartStmDma::Config ConsoleConfig()
        {
            hal::UartStmDma::Config config;
            config.baudrate = 921600;
            config.priority = InterruptPriorities::uart;
            return config;
        }
    }

    PlatformFactoryImpl::HalInitialization::HalInitialization()
    {
        HAL_Init();
        // Also enables the clock of the power control registers
        Clocks::Initialize();
        // The USB-C pull-downs out of reset load an encoder input and an LED output
        HAL_PWREx_DisableUCPDDeadBattery();
    }

    PlatformFactoryImpl::TerminalAndTracer::TerminalAndTracer(hal::DmaStm& dma)
        : transmitStream{ dma, hal::DmaChannelId{ Peripheral::DmaIndex, Peripheral::UartTxDmaChannel, Peripheral::uartTxDmaRequest } }
        , uart{ transmitStream, Peripheral::LpUartIndex, Pins::uartTx, Pins::uartRx, hal::lpUart, ConsoleConfig() }
    {}

    PlatformFactoryImpl::Cortex::Cortex(PlatformFactoryImpl& platform)
        : eventDispatcher{ watchdog, watchdogExpirationTimeout, [&platform]()
            {
                platform.OnWatchdogExpired();
            } }
    {}

    PlatformFactoryImpl::OverCurrentTrip::OverCurrentTrip(hal::DacStm& dac)
        : threshold{ Peripheral::overcurrentDacChannel, dac, hal::DigitalToAnalogPinImplStm::internal }
    {
        threshold.Set(Peripheral::overcurrentThresholdCounts);
        comparator.emplace(Peripheral::OvercurrentComparatorIndex, hal::dummyPinStm, hal::dummyPinStm, hal::dummyPinStm, ComparatorConfig());
    }

    hal::ComparatorBaseStm::Config PlatformFactoryImpl::OverCurrentTrip::ComparatorConfig()
    {
        hal::ComparatorBaseStm::Config config;
        config.inputPlus = Peripheral::overcurrentComparatorInput;
        config.inputMinus = hal::ComparatorBaseStm::Config::InputMinus::dacInternal;
        config.hysteresisMillivolts = Peripheral::overcurrentHysteresisMillivolts;
        return config;
    }

    PlatformFactoryImpl::Peripherals::Peripherals(PlatformFactoryImpl& platform)
        : cortex{ platform }
        , powerSupplyAdc{ powerSupplyConverter, Peripheral::powerSupplyAdcChannel, PowerSupplyAdcConfig() }
        , eepromI2c{ Peripheral::EepromI2cIndex, Pins::eepromScl, Pins::eepromSda, EepromI2cConfig() }
    {}

    PlatformFactoryImpl::PlatformFactoryImpl(const infra::Function<void()>& onInitialized)
        : gpio(hal::pinoutTableDefaultStm, hal::analogTableDefaultStm)
        , onInitialized(onInitialized)
        , resetCause(ReadAndClearResetCause())
    {
        cycleCounter.Start();

        if (persistentFaultData.IsValid())
        {
            FormatFaultData(persistentFaultData, faultStatusString);
            persistentFaultData.Invalidate();
        }

        ConfigureBoardIdPins();
        peripherals.emplace(*this);
        boardId = ReadBoardIdPins();

        NVIC_SetPriority(WWDG_IRQn, (1u << __NVIC_PRIO_BITS) - 1u);

        services::SetGlobalTracerInstance(peripherals->terminalAndTracer.tracer);
        this->onInitialized();
    }

    void PlatformFactoryImpl::Run()
    {
        peripherals->cortex.eventDispatcher.Run();
    }

    services::Tracer& PlatformFactoryImpl::Tracer()
    {
        return peripherals->terminalAndTracer.tracer;
    }

    services::TerminalWithCommands& PlatformFactoryImpl::Terminal()
    {
        return peripherals->terminalAndTracer.terminal;
    }

    hal::GpioPin& PlatformFactoryImpl::OperationalLed()
    {
        return Pins::operationalLed;
    }

    hal::GpioPin& PlatformFactoryImpl::WarningLed()
    {
        return Pins::warningLed;
    }

    hal::GpioPin& PlatformFactoryImpl::FailureLed()
    {
        return Pins::failureLed;
    }

    bool PlatformFactoryImpl::HasWarningLed() const
    {
        return BoardPeripherals::hasWarningLed;
    }

    std::optional<PlatformFactory::PowerStageThermometer> PlatformFactoryImpl::PowerStageTemperature()
    {
        return peripherals->board.PowerStageTemperature();
    }

    uint8_t PlatformFactoryImpl::BoardId() const
    {
        return boardId;
    }

    BoardKind PlatformFactoryImpl::GetBoardKind() const
    {
        return static_cast<BoardKind>(e_foc::board.kind);
    }

    void PlatformFactoryImpl::ConfigureBoardIdPins()
    {
        if constexpr (Peripheral::hasBoardIdPins)
        {
            Pins::boardId0.Config(hal::PinConfigType::input);
            Pins::boardId1.Config(hal::PinConfigType::input);
            Pins::boardId2.Config(hal::PinConfigType::input);
        }
    }

    uint8_t PlatformFactoryImpl::ReadBoardIdPins()
    {
        if constexpr (!Peripheral::hasBoardIdPins)
            return 0;

        const uint8_t bit0 = Pins::boardId0.Get() ? 0u : 1u;
        const uint8_t bit1 = Pins::boardId1.Get() ? 0u : 1u;
        const uint8_t bit2 = Pins::boardId2.Get() ? 0u : 1u;
        return static_cast<uint8_t>(bit0 | (bit1 << 1u) | (bit2 << 2u));
    }

    hal::Hertz PlatformFactoryImpl::SystemClock() const
    {
        return hal::Hertz(SystemCoreClock);
    }

    foc::Volts PlatformFactoryImpl::PowerSupplyVoltage()
    {
        return foc::Volts{ static_cast<float>(peripherals->powerSupplyAdc.Measure(1).front()) * adcToVoltsFactor };
    }

    foc::Ampere PlatformFactoryImpl::MaxCurrentSupported() const
    {
        return foc::Ampere(BoardCharacteristics::maxCurrentSupportedAmps);
    }

    void PlatformFactoryImpl::CurrentOffsets(const foc::PhaseCurrents& offsets)
    {
        shuntReadout.Offsets(offsets);
    }

    void PlatformFactoryImpl::ZeroVectorSlopes(const foc::PhaseCurrentSlopes& slopes)
    {
        shuntReadout.ZeroVectorSlopes(slopes);
    }

    drivers::DeadTimeLoss PlatformFactoryImpl::InverterDeadTimeLoss(std::chrono::nanoseconds deadTime) const
    {
        if (deadTime != std::chrono::nanoseconds{ BoardCharacteristics::measuredDeadBandNanoseconds })
            return {};

        return { std::chrono::nanoseconds{ BoardCharacteristics::effectiveDeadTimeNanoseconds }, foc::Ampere{ BoardCharacteristics::deadTimeKneeAmps } };
    }

    uint32_t PlatformFactoryImpl::DutyUpdateDelayPeriods() const
    {
        return 1;
    }

    foc::LowPriorityInterrupt& PlatformFactoryImpl::LowPriorityInterrupt()
    {
        return pendSvLowPriorityInterrupt;
    }

    hal::WatchDogStm::Config PlatformFactoryImpl::Cortex::WatchdogConfig()
    {
        hal::WatchDogStm::Config config;
        config.prescaler = WWDG_PRESCALER_8;
        return config;
    }

    void PlatformFactoryImpl::OnWatchdogExpired()
    {
        protectionTripped = true;
        CutPowerStage();
    }

    void PlatformFactoryImpl::ConfigureAdcAndPwm(hal::Hertz baseFrequency, std::chrono::nanoseconds deadTime, SampleAndHold sampleAndHold)
    {
        const auto periodCycles = baseFrequency.Value() == 0
                                      ? 0u
                                      : static_cast<uint32_t>(SystemCoreClock / baseFrequency.Value());
        controlLoopMetrics.Configure(static_cast<uint32_t>(static_cast<uint64_t>(periodCycles) * 3u / 4u), periodCycles);

        ReconfigureAdc(sampleAndHold);
        ReconfigurePwm(baseFrequency, deadTime);
        pwmBaseFrequency = baseFrequency;
    }

    void PlatformFactoryImpl::ReconfigureAdc(SampleAndHold sampleAndHold)
    {
        const auto samplingTime = toSamplingTime.at(static_cast<std::size_t>(sampleAndHold));

        if (peripherals->phaseCurrentAdc)
            peripherals->phaseCurrentAdc->Stop();

        peripherals->phaseCurrentAdc.reset();
        peripherals->phaseCurrentAdc.emplace(
            adcToAmpereSlope,
            adcToAmpereOffset,
            peripherals->phaseCurrentConverter,
            peripherals->phaseCurrentStream,
            Peripheral::phaseCurrentAdcTrigger,
            [this](hal::AdcMultiChannel::Samples samples)
            {
                MonitorBoard(samples);
            },
            hal::AdcPinConfig{ Pins::currentPhaseA, samplingTime },
            hal::AdcPinConfig{ Pins::currentPhaseB, samplingTime },
            hal::AdcPinConfig{ Pins::currentPhaseC, samplingTime },
            hal::AdcPinConfig{ Pins::currentTotal, samplingTime },
            hal::AdcPinConfig{ Pins::powerSupplyVoltage, samplingTime });

        auto& dmaHandler = *hal::cortex::InterruptTable::Instance().Handler(Peripheral::phaseCurrentDmaIrq);
        dmaHandler.Unregister();
        dmaHandler.Register(Peripheral::phaseCurrentDmaIrq, InterruptPriorities::phaseCurrentAdc);
    }

    void PlatformFactoryImpl::ReconfigurePwm(hal::Hertz baseFrequency, std::chrono::nanoseconds deadTime)
    {
        peripherals->pwm.reset();
        driven = false;

        hal::PwmStm::Config config;
        config.alignment = hal::PwmStm::Alignment::centerAlignedBothCounting;
        config.triggerOutput = hal::PwmStm::TriggerOutput::compareChannel4;
        config.deadTime.emplace();
        config.deadTime->duration = deadTime;
        config.breakInput.emplace();
        config.breakInput->activeHigh = BoardPeripherals::gateSupplyFaultLevel;
        config.breakInput->filter = Peripheral::overcurrentBreakFilter;
        config.breakInput->sources = infra::MakeRange(overCurrentBreakSources);
        config.breakInput2 = peripherals->board.OverVoltageBreak();

        peripherals->pwm.emplace(Peripheral::PwmTimerIndex, infra::MakeRange(Peripheral::pwmPhases), peripherals->board.GateSupplyPin(), hal::dummyPinStm, config);
        peripherals->pwm->SetBaseFrequency(baseFrequency);
        ClearHardwareTrip();

        ConfigureSamplingTrigger();
    }

    void PlatformFactoryImpl::ConfigureSamplingTrigger()
    {
        constexpr uint32_t triggerLeadTicks{ 8 };
        auto timer = hal::peripheralTimer[Peripheral::PwmTimerIndex - 1];

        LL_TIM_OC_SetCompareCH4(timer, LL_TIM_GetAutoReload(timer) - triggerLeadTicks);
        LL_TIM_OC_SetMode(timer, LL_TIM_CHANNEL_CH4, LL_TIM_OCMODE_PWM2);
        LL_TIM_SetRepetitionCounter(timer, 1);
    }

    void PlatformFactoryImpl::MonitorBoard(hal::AdcMultiChannel::Samples samples)
    {
        const auto currentTotal = samples[currentTotalSample];
        const auto powerSupply = samples[powerSupplySample];

        if (HardwareTripLatched())
            ReportHardwareTrip();
        else if (currentTotal > Peripheral::overcurrentThresholdCounts)
            TripProtection(BoardProtectionReason::overCurrent);
        else if (powerSupply > Peripheral::overvoltageThresholdCounts)
            TripProtection(BoardProtectionReason::overVoltage);
        else if (powerSupply < Peripheral::undervoltageThresholdCounts)
            TripProtection(BoardProtectionReason::underVoltage);
    }

    bool PlatformFactoryImpl::HardwareTripLatched()
    {
        return (hal::peripheralTimer[Peripheral::PwmTimerIndex - 1]->SR & (TIM_SR_BIF | TIM_SR_B2IF)) != 0;
    }

    void PlatformFactoryImpl::ReportHardwareTrip()
    {
        const auto overVoltageLatched = LL_TIM_IsActiveFlag_BRK2(hal::peripheralTimer[Peripheral::PwmTimerIndex - 1]) != 0;
        TripProtection(HardwareTripReason(overVoltageLatched, peripherals->board.GateSupplyFault()));
    }

    void PlatformFactoryImpl::ClearHardwareTrip()
    {
        auto timer = hal::peripheralTimer[Peripheral::PwmTimerIndex - 1];

        LL_TIM_ClearFlag_BRK(timer);
        LL_TIM_ClearFlag_BRK2(timer);
    }

    void PlatformFactoryImpl::TripProtection(BoardProtectionReason reason)
    {
        CutPowerStage();

        if (protectionTripped)
            return;

        protectionTripped = true;
        infra::EventDispatcher::Instance().Schedule([this, reason]()
            {
                if (onFaultCallback)
                    onFaultCallback(reason);
            });
    }

    void PlatformFactoryImpl::SetEncoderResolution(uint32_t resolution)
    {
        hal::SynchronousQuadratureEncoderStm::Config config;
        config.resolution = resolution;
        config.invertPhaseA = Peripheral::encoderInvertPhaseA;
        config.filter = 3;

        peripherals->encoder.reset();
        peripherals->encoder.emplace(resolution, Peripheral::EncoderTimerIndex, Pins::encoderA, Pins::encoderB, Pins::encoderZ, config);
    }

    services::CanBusError PlatformFactoryImpl::ToAdapterError(hal::FdCanStm::Error error)
    {
        switch (error)
        {
            case hal::FdCanStm::Error::busOff:
                return services::CanBusError::busOff;
            case hal::FdCanStm::Error::errorPassive:
                return services::CanBusError::errorPassive;
            case hal::FdCanStm::Error::errorWarning:
                return services::CanBusError::errorWarning;
            case hal::FdCanStm::Error::messageLost:
                return services::CanBusError::messageLost;
            case hal::FdCanStm::Error::ackError:
                return services::CanBusError::ackError;
            case hal::FdCanStm::Error::stuffError:
                return services::CanBusError::stuffError;
            case hal::FdCanStm::Error::formError:
                return services::CanBusError::formError;
            case hal::FdCanStm::Error::crcError:
                return services::CanBusError::crcError;
            case hal::FdCanStm::Error::bit0Error:
                return services::CanBusError::bit0Error;
            case hal::FdCanStm::Error::bit1Error:
                return services::CanBusError::bit1Error;
            default:
                return services::CanBusError::other;
        }
    }

    void PlatformFactoryImpl::ConfigureCanBus(uint32_t bitRate, bool testMode)
    {
        hal::FdCanStm::Config canConfig;
        canConfig.timing = hal::FdCanStm::BitRate{ bitRate };
        canConfig.testMode = testMode;
        canConfig.interruptPriority = InterruptPriorities::can;

        peripherals->canBus.reset();
        peripherals->canBus.emplace(
            Peripheral::CanIndex,
            Pins::canRx,
            Pins::canTx,
            canConfig,
            infra::Function<void(hal::FdCanStm::Error)>([this](hal::FdCanStm::Error error)
                {
                    peripherals->canBus->InvokeErrorHandler(ToAdapterError(error));
                }));

        diagnostics.AttachCanBus(*peripherals->canBus);
    }

    services::MonitoredCan& PlatformFactoryImpl::CanBus()
    {
        return *peripherals->canBus;
    }

    void PlatformFactoryImpl::PhaseCurrentsReady(const infra::Function<void(foc::PhaseCurrents)>& onDone)
    {
        onPhaseCurrentsReady.Set(onDone);
        peripherals->phaseCurrentAdc->Measure([this](foc::Ampere a, foc::Ampere b, foc::Ampere c)
            {
                const auto entryCycles = cycleCounter.Cycles();

                const auto currents = shuntReadout.Read(foc::PhaseCurrents{ a, b, c });

                if (protectionTripped)
                    CutPowerStage();
                else if (ExceedsOverCurrent(currents.a, currents.b, currents.c, foc::Ampere{ BoardCharacteristics::overcurrentThresholdAmps }))
                    TripProtection(BoardProtectionReason::overCurrent);
                else
                    onPhaseCurrentsReady(currents);

                controlLoopMetrics.Record(cycleCounter.Cycles() - entryCycles);
                if (hal::cortex::InterruptPending(hal::cortex::ActiveInterrupt()))
                    controlLoopMetrics.RecordReentry();
            });
    }

    void PlatformFactoryImpl::ThreePhasePwmOutput(const foc::PhasePwmDutyCycles& dutyPhases)
    {
        if (protectionTripped || (driven && HardwareTripLatched()))
            return;

        if (!driven && !BeginDrive())
            return;

        const auto readable = foc::KeepLowSideShuntsReadable(dutyPhases, Peripheral::maxReadableDuty, Peripheral::maxDuty);
        shuntReadout.Applied(readable);

        peripherals->pwm->Start(readable.a, readable.b, readable.c);

        // Starting the PWM enables the outputs again, also when a trip came during the start
        if (protectionTripped || HardwareTripLatched())
            CutPowerStage();
    }

    // A trip that came and went while the bridge was stopped is stale; one whose condition holds latches again
    bool PlatformFactoryImpl::BeginDrive()
    {
        ClearHardwareTrip();

        if (HardwareTripLatched())
        {
            ReportHardwareTrip();
            return false;
        }

        driven = true;
        return true;
    }

    void PlatformFactoryImpl::Start()
    {
        if (protectionTripped || (driven && HardwareTripLatched()))
            return;

        if (!driven && !BeginDrive())
            return;

        peripherals->pwm->Start(hal::DutyCycle::FromPercent(1), hal::DutyCycle::FromPercent(1), hal::DutyCycle::FromPercent(1));

        // Starting the PWM enables the outputs again, also when a trip came during the start
        if (protectionTripped || HardwareTripLatched())
            CutPowerStage();
    }

    void PlatformFactoryImpl::Stop()
    {
        peripherals->pwm->Stop();
        shuntReadout.ClearSlopes();

        if (driven && HardwareTripLatched())
            ReportHardwareTrip();

        driven = false;

        ClearHardwareTrip();
        protectionTripped = false;
    }

    hal::Hertz PlatformFactoryImpl::BaseFrequency() const
    {
        return pwmBaseFrequency;
    }

    foc::Radians PlatformFactoryImpl::Read()
    {
        if (!peripherals->encoder)
            return foc::Radians{ 0.0f };
        return encoderZero.AngleOf(peripherals->encoder->Read());
    }

    void PlatformFactoryImpl::Set(foc::Radians value)
    {
        if (peripherals->encoder)
            encoderZero.Set(peripherals->encoder->Read(), value);
    }

    void PlatformFactoryImpl::SetZero()
    {
        if (peripherals->encoder)
            encoderZero.SetZero(peripherals->encoder->Read());
    }

    std::optional<std::reference_wrapper<drivers::EncoderIndex>> PlatformFactoryImpl::EncoderIndexChannel()
    {
        return *this;
    }

    bool PlatformFactoryImpl::HasIndex() const
    {
        return peripherals->encoder.has_value();
    }

    void PlatformFactoryImpl::ArmIndex()
    {
        indexLatched = false;

        if (peripherals->encoder)
            peripherals->encoder->Encoder().EnableIndex();
    }

    bool PlatformFactoryImpl::IndexSeen()
    {
        if (peripherals->encoder && peripherals->encoder->Encoder().IndexAsserted())
            indexLatched = true;

        return indexLatched;
    }

    hal::Eeprom& PlatformFactoryImpl::Eeprom()
    {
        return peripherals->eeprom;
    }

    std::optional<services::FirmwareStaging> PlatformFactoryImpl::Staging()
    {
        return peripherals->board.Staging();
    }

    void PlatformFactoryImpl::RegisterBoardProtection(const infra::Function<void(PlatformFactory::BoardProtectionReason)>& onProtection)
    {
        onFaultCallback = onProtection;
    }

    PlatformFactory::BoardProtectionState PlatformFactoryImpl::BoardProtectionStatus()
    {
        // The stop cannot clear a latch whose condition still held then
        if (!driven)
            ClearHardwareTrip();

        return EvaluateBoardProtection(protectionTripped, HardwareTripLatched() || peripherals->board.GateSupplyFault(), ProtectionLimits(), [this]()
            {
                return PowerSupplyVoltage();
            });
    }

    void PlatformFactoryImpl::Reset()
    {
        NVIC_SystemReset();
    }

    ResetCause PlatformFactoryImpl::GetResetCause() const
    {
        return resetCause;
    }

    infra::BoundedConstString PlatformFactoryImpl::FaultStatus() const
    {
        return faultStatusString;
    }

    PlatformDiagnostics& PlatformFactoryImpl::Diagnostics()
    {
        return diagnostics;
    }
}
