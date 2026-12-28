#include "tools/can_commander/gui/TelemetryPanel.hpp"
#include "e-foc-protocol/contract/FocMotorMessages.hpp"
#include "tools/can_commander/gui/DisplayFormat.hpp"
#include "tools/can_commander/logic/MotorSettings.hpp"
#include "tools/can_commander/logic/SetpointAxis.hpp"
#include "ui/backend/qt/QtConversions.hpp"
#include "ui/backend/qt/QtTheme.hpp"
#include "ui/theme/Theme.hpp"
#include <QFormLayout>
#include <QGroupBox>
#include <QVBoxLayout>
#include <chrono>
#include <cmath>

namespace tool
{
    using namespace services;

    namespace
    {
        using ui::backend::qt::ToQt;
        using ui::model::FieldId;
        using ui::model::FieldKind;
        using ui::model::FieldSpec;
        using ui::model::ReadOutStyle;

        constexpr FieldId idCurrent{ 1 };
        constexpr FieldId iqCurrent{ 2 };
        constexpr FieldId speed{ 3 };
        constexpr FieldId position{ 4 };

        constexpr FieldId resistance{ 11 };
        constexpr FieldId inductance{ 12 };
        constexpr FieldId polePairs{ 13 };

        constexpr FieldSpec ReadOut(FieldId id, std::string_view label, std::string_view suffix, int decimals, ReadOutStyle style = ReadOutStyle::Fixed)
        {
            return FieldSpec{ id, ui::model::noGroup, FieldKind::ReadOut, label, suffix, { 0.0, 0.0, 0.0, 0.0, static_cast<std::uint8_t>(decimals), 0.0, style }, {}, {}, {} };
        }

        const std::array<FieldSpec, 4> measurementFields{
            ReadOut(idCurrent, "Id current:", " A", DecimalsFor(can::focStreamCurrentScale)),
            ReadOut(iqCurrent, "Iq current:", " A", DecimalsFor(can::focStreamCurrentScale)),
            ReadOut(speed, "Speed:", SpeedAxis().Suffix(), SpeedAxis().Decimals()),
            ReadOut(position, "Position:", PositionAxis().Suffix(), PositionAxis().Decimals())
        };

        constexpr std::chrono::milliseconds streamRefreshInterval{ 40 };

        constexpr std::array<FieldSpec, 3> parameterFields{
            ReadOut(resistance, "Resistance:", " Ω", 4, ReadOutStyle::Significant),
            ReadOut(inductance, "Inductance:", " mH", 4, ReadOutStyle::Significant),
            ReadOut(polePairs, "Pole pairs:", "", 0)
        };

        constexpr const char* placeholder{ "—" };
    }

    TelemetryPanel::TelemetryPanel(QWidget* parent)
        : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);

        auto* statusGroup = new QGroupBox("Motor Status");
        auto* statusLayout = new QFormLayout(statusGroup);
        motorStateLabel = new QLabel();
        faultLabel = new QLabel();
        targetReachedLabel = new QLabel();
        targetReachedLabel->setToolTip(ToQt(PresentationOf(can::FocParameter::targetReached).description));
        statusLayout->addRow("State:", motorStateLabel);
        statusLayout->addRow("Fault:", faultLabel);
        statusLayout->addRow(ToQt(PresentationOf(can::FocParameter::targetReached).label), targetReachedLabel);
        homedLabel = new QLabel();
        homedLabel->setToolTip(ToQt(PresentationOf(can::FocParameter::homed).description));
        statusLayout->addRow(ToQt(PresentationOf(can::FocParameter::homed).label), homedLabel);
        enableInputLabel = new QLabel();
        enableInputLabel->setToolTip(ToQt(PresentationOf(can::FocParameter::enableInputState).description));
        statusLayout->addRow(ToQt(PresentationOf(can::FocParameter::enableInputState).label), enableInputLabel);
        externalFaultInputLabel = new QLabel();
        externalFaultInputLabel->setToolTip(ToQt(PresentationOf(can::FocParameter::externalFaultInputState).description));
        statusLayout->addRow(ToQt(PresentationOf(can::FocParameter::externalFaultInputState).label), externalFaultInputLabel);
        windingTemperatureLabel = new QLabel();
        windingTemperatureLabel->setToolTip(ToQt(PresentationOf(can::FocParameter::windingTemperature).description));
        statusLayout->addRow(ToQt(PresentationOf(can::FocParameter::windingTemperature).label), windingTemperatureLabel);
        layout->addWidget(statusGroup);

        BuildForm(measurements, measurementFields, measurementValues, "Measurements");
        layout->addWidget(measurements.view->parentWidget());
        BuildForm(parameters, parameterFields, parameterValues, "Identified Parameters");
        layout->addWidget(parameters.view->parentWidget());
        layout->addStretch();

        streamRefresh.setSingleShot(true);
        streamRefresh.setInterval(streamRefreshInterval);
        connect(&streamRefresh, &QTimer::timeout, this, &TelemetryPanel::ShowLatestStreamSample);

        Clear();
    }

    TelemetryPanel::~TelemetryPanel()
    {
        // ~QtFormView resets the callbacks it installed on its FormModel, and that model is a
        // member which unwinds before ~QWidget deletes its children.
        delete measurements.view;
        delete parameters.view;
    }

    void TelemetryPanel::BuildForm(Form& form, std::span<const FieldSpec> fields, std::span<ui::model::FieldValue> values, const char* title)
    {
        form.spec = ui::model::FormSpec{ {}, fields, {}, {} };
        form.model.emplace(form.spec, values, std::span<ui::model::TableModel>{});

        auto* group = new QGroupBox(title);
        auto* groupLayout = new QVBoxLayout(group);
        form.view = new ui::backend::qt::QtFormView{ group };
        form.view->Build(*form.model);
        groupLayout->addWidget(form.view);
    }

    void TelemetryPanel::Show(Form& form, FieldId field, double value)
    {
        form.model->SetNumber(field, value);
        form.view->Refresh(field);
    }

    void TelemetryPanel::ShowPlaceholders(const Form& form)
    {
        for (const auto& field : form.spec.fields)
            if (auto* label = qobject_cast<QLabel*>(form.view->ControlFor(field.id)))
                label->setText(placeholder);
    }

    void TelemetryPanel::Clear()
    {
        streamRefresh.stop();
        latestStreamSample.reset();
        motorStateLabel->setText(placeholder);
        ui::backend::qt::StyleStatusLabel(*motorStateLabel, ui::theme::StatusLevel::Neutral);
        faultLabel->setText(placeholder);
        ui::backend::qt::StyleStatusLabel(*faultLabel, ui::theme::StatusLevel::Neutral);
        targetReachedLabel->setText(placeholder);
        ui::backend::qt::StyleStatusLabel(*targetReachedLabel, ui::theme::StatusLevel::Neutral);
        windingTemperatureLabel->setText(placeholder);
        for (auto* label : { homedLabel, enableInputLabel, externalFaultInputLabel })
        {
            label->setText(placeholder);
            ui::backend::qt::StyleStatusLabel(*label, ui::theme::StatusLevel::Neutral);
        }
        ShowPlaceholders(measurements);
        ShowPlaceholders(parameters);
    }

    void TelemetryPanel::OnMotorStatus(FocMotorState state, FocFaultCode fault)
    {
        motorStateLabel->setText(MotorStateName(state));
        const auto level = state == FocMotorState::fault      ? ui::theme::StatusLevel::Fault
                           : state == FocMotorState::running  ? ui::theme::StatusLevel::Ok
                           : state == FocMotorState::stopping ? ui::theme::StatusLevel::Warning
                                                              : ui::theme::StatusLevel::Neutral;
        ui::backend::qt::StyleStatusLabel(*motorStateLabel, level);
        ShowFault(fault);
    }

    // The stream's position is the angle within the turn, which places the waveforms; the read-out shows the
    // multi-turn position of the motion telemetry.
    void TelemetryPanel::OnCurrentStream(float idCurrentValue, float iqCurrentValue, float)
    {
        latestStreamSample = StreamSample{ idCurrentValue, iqCurrentValue };
        if (!streamRefresh.isActive())
            streamRefresh.start();
    }

    void TelemetryPanel::ShowLatestStreamSample()
    {
        if (!latestStreamSample)
            return;

        Show(measurements, idCurrent, static_cast<double>(latestStreamSample->idCurrent));
        Show(measurements, iqCurrent, static_cast<double>(latestStreamSample->iqCurrent));
        latestStreamSample.reset();
    }

    void TelemetryPanel::OnSpeedPosition(float speedValue, float positionValue)
    {
        Show(measurements, speed, SpeedAxis().DisplayOfSi(speedValue));
        Show(measurements, position, PositionAxis().DisplayOfSi(positionValue));
    }

    void TelemetryPanel::OnFaultEvent(FocFaultCode fault)
    {
        ShowFault(fault);
    }

    void TelemetryPanel::OnMotorParameter(can::FocParameter parameter, float value)
    {
        if (parameter == can::FocParameter::resistance)
            Show(parameters, resistance, static_cast<double>(value));
        else if (parameter == can::FocParameter::inductance)
            Show(parameters, inductance, static_cast<double>(value));
        else if (parameter == can::FocParameter::polePairs)
            Show(parameters, polePairs, static_cast<double>(value));
    }

    void TelemetryPanel::OnTargetReached(bool reached)
    {
        targetReachedLabel->setText(reached ? "Yes" : "No");
        ui::backend::qt::StyleStatusLabel(*targetReachedLabel, reached ? ui::theme::StatusLevel::Ok : ui::theme::StatusLevel::Neutral);
    }

    void TelemetryPanel::OnHomed(bool homed)
    {
        homedLabel->setText(homed ? "Yes" : "No");
        ui::backend::qt::StyleStatusLabel(*homedLabel, homed ? ui::theme::StatusLevel::Ok : ui::theme::StatusLevel::Neutral);
    }

    void TelemetryPanel::OnInterlockInput(can::FocParameter input, float state)
    {
        auto& label = input == can::FocParameter::enableInputState ? *enableInputLabel : *externalFaultInputLabel;
        const auto low = state == 1.0f;

        label.setText(ToQt(InterlockStateName(state)));
        ui::backend::qt::StyleStatusLabel(label, low ? ui::theme::StatusLevel::Fault : ui::theme::StatusLevel::Neutral);
    }

    void TelemetryPanel::OnWindingTemperature(float celsius)
    {
        windingTemperatureLabel->setText(std::isfinite(celsius) ? QString("%1 \u00B0C").arg(static_cast<double>(celsius), 0, 'f', 0) : QString(placeholder));
    }

    void TelemetryPanel::ShowFault(FocFaultCode fault)
    {
        faultLabel->setText(FaultCodeName(fault));
        ui::backend::qt::StyleStatusLabel(*faultLabel, fault == FocFaultCode::none ? ui::theme::StatusLevel::Ok : ui::theme::StatusLevel::Fault);
    }

    QString TelemetryPanel::MotorStateName(FocMotorState state)
    {
        switch (state)
        {
            case FocMotorState::idle:
                return "Idle";
            case FocMotorState::running:
                return "Running";
            case FocMotorState::fault:
                return "Fault";
            case FocMotorState::calibrating:
                return "Calibrating";
            case FocMotorState::partialCalibration:
                return "Partially calibrated";
            case FocMotorState::ready:
                return "Ready";
            case FocMotorState::stopping:
                return "Stopping";
            default:
                return "Unknown";
        }
    }

    QString TelemetryPanel::FaultCodeName(FocFaultCode fault)
    {
        switch (fault)
        {
            case FocFaultCode::none:
                return "None";
            case FocFaultCode::overCurrent:
                return "Over current";
            case FocFaultCode::overVoltage:
                return "Over voltage";
            case FocFaultCode::underVoltage:
                return "Under voltage";
            case FocFaultCode::overTemperature:
                return "Over temperature";
            case FocFaultCode::sensorFault:
                return "Sensor fault";
            case FocFaultCode::stall:
                return "Stall";
            case FocFaultCode::phaseMissing:
                return "Phase missing";
            case FocFaultCode::hardwareFault:
                return "Hardware fault";
            case FocFaultCode::calibrationFailed:
                return "Calibration failed";
            case FocFaultCode::overSpeed:
                return "Overspeed";
            case FocFaultCode::followingError:
                return "Following error";
            case FocFaultCode::commandTimeout:
                return "Command timeout";
            case FocFaultCode::positionLimit:
                return "Position limit";
            case FocFaultCode::externalFault:
                return "External fault";
            default:
                return "Unknown";
        }
    }
}
