# e-foc — Design Booklet

The design reference for **e-foc**, a real-time Field-Oriented Control firmware for BLDC/PMSM motors on
bare-metal embedded systems. The booklet has six parts. The theory foundations read in order, from the
motor itself to the closed loops around it, the trade-offs between controllers, the numbers that matter
and the disturbances the loops must live with. The practical part covers what the hardware and the
firmware add: the power stage, the sensing chain and low-side shunts, the motor's imperfections and the
implementation. The theory reference holds one chapter per controller algorithm and identification
method. The architecture part structures the firmware, the design part describes each component, and the
verification and validation part describes how the drive is tested against its requirements.

No source code appears here. Each chapter describes behaviour, structure, and responsibilities at the
level a hardware or control engineer needs to understand the system without reading implementation
files. The builder numbers the chapters in the order the tables below list them.

## Theory — Foundations

| Chapter                                                                       | What it covers                                                                     |
|-------------------------------------------------------------------------------|------------------------------------------------------------------------------------|
| [The Permanent-Magnet Motor — Physical Picture](../theory/motor-physics.md)   | Coils, magnets, the rotating field, torque angle, back-EMF, six-step vs sinusoidal |
| [PMSM Mathematical Model](../theory/motor-model.md)                           | abc → space vector → αβ → dq; torque; mechanics; operating envelope                |
| [Closed-Loop Control of a PMSM](../theory/closed-loop-control.md)             | S and T, the cascade, feedback signals, anti-windup, sampling and delay            |
| [Field-Oriented Control](../theory/foc.md)                                    | Transforms as computed, SVM, lookup table, complete FOC loop                       |
| [PMSM Plant Models](../theory/foc-plant-models.md)                            | Current, speed and position plants; ZOH discretisation; reference motors           |
| [FOC Controllers — Map and Trade-offs](../theory/advanced-controllers.md)     | What each algorithm assumes, gains and costs; decision flow                        |
| [The Numbers That Matter](../theory/numbers-to-know.md)                       | Time scales, constants, voltage budget, resolutions, rules of thumb                |
| [Disturbances, Non-Idealities and Noise](../theory/disturbances-and-noise.md) | Where errors enter, their frequency signatures, mitigations                        |

## Theory — Practical Implementation

| Chapter                                                                                                     | What it covers                                                                                 |
|-------------------------------------------------------------------------------------------------------------|------------------------------------------------------------------------------------------------|
| [The Power Stage — MOSFETs, Half-Bridges and Dead Time](../theory/power-stage.md)                           | Switches, gate drive and bootstrap, shoot-through, dead time, losses, DC link, protection      |
| [The Sensing Chain — Shunts, Amplifiers, ADC and Encoder](../theory/sensing-chain.md)                       | Shunt topologies, op-amp offset and drift, gain errors, ADC timing, encoder, error budget      |
| [Low-Side Shunt Current Sensing and How to Configure the PWM for It](../theory/low-side-current-sensing.md) | Shunt states, the common 000 window, hidden phases, duty shifting, PWM and ADC checklist       |
| [Cogging and Other Motor Imperfections](../theory/cogging-and-motor-imperfections.md)                       | Cogging periodicity, effects, measurement and feed-forward; harmonics, saturation, temperature |
| [From Equations to Firmware — Practical Implementation](../theory/firmware-implementation.md)               | Interrupt structure, cycle budget, duty delay, numerics, determinism, calibration order        |

## Theory — Controller and Identification Reference

| Chapter                                                                               | What it covers                                              |
|---------------------------------------------------------------------------------------|-------------------------------------------------------------|
| [Current Loop — PI (baseline)](../theory/current-loop-pi.md)                          | Pole-zero cancellation, gain normalisation, anti-windup     |
| [Current Loop — Decoupled PID (A1)](../theory/current-loop-decoupled-pid.md)          | Cross-coupling + back-EMF feedforward                       |
| [Current Loop — Deadbeat (A2)](../theory/current-loop-deadbeat.md)                    | 1-step and 2-step plant inversion; maximum servo stiffness  |
| [Current Loop — Sliding-Mode (A3)](../theory/current-loop-sliding-mode.md)            | Robust to Rs/Ls mismatch; boundary-layer saturation         |
| [Speed Loop — PI (baseline)](../theory/speed-loop-pi.md)                              | Speed plant, pole-zero cancellation, anti-windup            |
| [Speed Loop — LQI (S1)](../theory/speed-loop-lqi.md)                                  | DARE-optimal gains from J, Bf; systematic tuning            |
| [Speed Loop — ADRC (S2)](../theory/speed-loop-adrc.md)                                | Extended State Observer; explicit disturbance cancellation  |
| [Speed Loop — Two-DOF (S3)](../theory/speed-loop-two-dof.md)                          | Decoupled tracking and stiffness via reference pre-filter   |
| [Position Loop — PI (baseline)](../theory/position-loop-pid.md)                       | PI in velocity form; bandwidth = Kp; angle-error wrapping   |
| [Position Loop — LQR/LQI (P1)](../theory/position-loop-lqr-lqi.md)                    | DARE-optimal simultaneous θ, ω regulation                   |
| [Position Loop — Cascade P (P2)](../theory/position-loop-cascade-p.md)                | Industry-standard Kv architecture; velocity feedforward     |
| [Position Loop — Two-DOF (P3)](../theory/position-loop-two-dof.md)                    | Decoupled tracking and stiffness; angle-wrapping pre-filter |
| [Position Motion Profile](../theory/position-motion-profile.md)                       | Trapezoidal reference, replan, and feed-forward             |
| [Resistance and Inductance Estimation](../theory/resistance-inductance-estimation.md) | RLS-based online electrical parameter identification        |
| [Friction and Inertia Estimation](../theory/friction-inertia-estimation.md)           | RLS-based online mechanical parameter identification        |
| [Motor Alignment](../theory/alignment.md)                                             | Rotor flux alignment procedure and angle offset calibration |

## Architecture

| Chapter                                          | What it covers                                                  |
|--------------------------------------------------|-----------------------------------------------------------------|
| [System Architecture](../architecture/system.md) | Layer decomposition, component ownership, real-time constraints |

## Design

| Chapter                                                                                | What it covers                                                                         |
|----------------------------------------------------------------------------------------|----------------------------------------------------------------------------------------|
| [FOC Mathematical Transforms](../design/foc-transforms.md)                             | Clarke, Park, inverse Park, SVM — component responsibilities                           |
| [FOC Torque Control](../design/foc-torque.md)                                          | Current-loop component design, PI anti-windup, ISR flow                                |
| [FOC Speed Control](../design/foc-speed.md)                                            | Speed-loop component design, 1 kHz handler flow                                        |
| [FOC Position Control](../design/foc-position.md)                                      | Position-loop component design, handler flow                                           |
| [Position Tracker](../design/position-tracker.md)                                      | Multi-turn position: turn counting and its handover with the position cascade          |
| [Runtime Controller Selection](../design/controller-selection.md)                      | Heap-free variant storage, std::visit dispatch, state gating                           |
| [Service: FOC State Machine](../design/state-machine.md)                               | States, transitions, guards, and the enable/disable lifecycle                          |
| [Service: Motor Alignment](../design/service-alignment.md)                             | Alignment sequence, completion signalling, error handling                              |
| [Service: Encoder Index Search](../design/service-index-search.md)                     | Index angle at commissioning, rotor reference from the index at power-up               |
| [Service: Electrical Parameters Identification](../design/service-electrical-ident.md) | RLS service design, result storage, calibration lifecycle                              |
| [Service: Rotor Standstill](../design/service-standstill.md)                           | Waits for the rotor to come to rest before the offsets are measured                    |
| [Service: Bus Voltage](../design/service-bus-voltage.md)                               | Measures the bus every 10 ms so that the duties follow it                              |
| [Service: Current Sensor Offsets](../design/service-current-offsets.md)                | Offset measurement at calibration, correction of every phase-current sample            |
| [Service: Dead-Time Compensation](../design/service-dead-time-compensation.md)         | Correction of every duty for the bridge's dead-time loss, the board's figures          |
| [Platform: Phase-Current Sample Rate](../design/platform-phase-current-rate.md)        | Per-period platform samples, decimated in one place to the rate a consumer asks for    |
| [Platform: Phase-Current Sampling Skew](../design/platform-sampling-skew.md)           | Each phase brought back to the window centre along its zero-vector slope               |
| [Service: Cogging Compensation](../design/service-cogging-compensation.md)             | Cogging torque map at calibration, current feed-forward in the cascades                |
| [Service: Flux Linkage Identification](../design/service-flux-linkage-ident.md)        | Flux linkage from the back-EMF while the rotor coasts, before the mechanical step      |
| [Service: Mechanical Parameters Identification](../design/service-mechanical-ident.md) | Mechanical RLS service design and excitation strategy                                  |
| [Service: Non-Volatile Memory](../design/service-nvm.md)                               | NVM layout, versioning, parameter persistence                                          |
| [Service: Command-Line Interface](../design/service-cli.md)                            | Bring-up command line of `hardware_test` and the startup banner                        |
| [CAN Service Layer](../design/service-can.md)                                          | CAN service design, message dispatch, FOC command/response flow                        |
| [Service: Status LEDs](../design/service-leds.md)                                      | Green, amber and red LED patterns, blink codes of the latched faults                   |
| [Service: Firmware Upgrade](../design/service-firmware-upgrade.md)                     | Receiving a firmware pack over CAN, checking it and restarting into the bootloader     |
| [Error Handling](../design/error-handling.md)                                          | Error taxonomy, propagation, recovery, and safe-state entry                            |
| [Drive Interlock Inputs](../design/drive-interlock-inputs.md)                          | Enable input and external fault input: cut, refusal, restart and defaults              |
| [Regeneration Limit](../design/regeneration-limit.md)                                  | Braking power returned to the bus: limit, d-axis heat and setting                      |
| [Watchdog](../design/watchdog.md)                                                      | Event dispatcher supervised by the MCU watchdog, power-stage cutoff on expiry          |
| [Bootloader](../design/bootloader.md)                                                  | Flash layout, pack verification and decryption, installation, the check at every reset |
| [Fault Supervision](../design/fault-supervision.md)                                    | Encoder loss and stall detection from the event loop, drive-wide settings              |
| [Tool: CAN Commander](../design/tool-can-commander.md)                                 | Desktop commander, issue log, update check, Windows and Debian installers              |
| [Virtual Motor](../design/virtual-motor.md)                                            | Shipping application on the host against the plant, on a virtual CAN bus               |
| [Tool: Virtual Motor](../design/tool-virtual-motor.md)                                 | Starting virtual motors, their plant views, disturbances and faults                    |

## Verification and Validation

| Chapter                                                                        | What it covers                                                                |
|--------------------------------------------------------------------------------|-------------------------------------------------------------------------------|
| [Integration Testing](../verification_and_validation/integration-testing.md)   | Test architecture, fixture composition, requirement tiers, coverage strategy  |
| [Software in the Loop](../verification_and_validation/software-in-the-loop.md) | The emulated target, the plant description, the scenario channels and metrics |

## Building the booklet

CI builds the booklet in the [`embedded-devcontainer-documentation`](https://hub.docker.com/r/gabrielfrasantos/embedded-devcontainer-documentation) container image, which contains all
dependencies (mermaid-cli, Pandoc, and a XeLaTeX toolchain). Use that image, or install the same
tools, then build both outputs:

```
python documentation/tools/build-foc-booklet.py --format all documents
```

Outputs land in `build/booklet/`:

| Path              | Content                                                                          |
|-------------------|----------------------------------------------------------------------------------|
| `eFocDesign.pdf`  | The complete booklet as a single PDF                                             |
| `documents/`      | One PDF per document, in `design/`, `theory/` and `verification_and_validation/` |
| `site/index.html` | Static site: landing page plus one page per chapter                              |
| `book.md`         | Assembled Markdown the PDF is rendered from                                      |

`--format` takes one or more of `pdf`, `html`, `documents` and `all` (`pdf` and `html`); `--version` names and
stamps the document PDFs with a release tag; `--traceability-matrix` adds the traceability matrix to them;
`--skip-diagrams` leaves Mermaid fences as code blocks when mmdc is unavailable; `--assemble-only` stops after
writing `book.md`.

Every PDF opens with the standard two-sided front matter: a title page with the title, the author and the
date, a blank page, the contents, a blank page, then the body on a right-hand page. A document's title page
takes the title, version, status and date from its front matter; the metadata table and the template notes
after it are left out of every PDF and of the site. The PDFs take each Mermaid diagram as a PDF that mermaid-cli
renders through its browser (a PNG at three times the size where mermaid-cli has no `--pdfFit`), since flowchart and state labels are HTML that an SVG rasteriser drops; the site
takes the SVG. Tables with long lines take column widths from their content, and their cells wrap and hyphenate.

CI builds every output on every pull request that touches `documentation/` and publishes the site to GitHub
Pages on `main`. The release puts the booklet and the document PDFs in one `e_foc-documentation-<tag>.zip`.

## Adding or changing a chapter

1. Check that the material does not belong to an existing document. Theory belongs in
   `documentation/theory/`, architecture decisions in `documentation/architecture/system.md`,
   component design in `documentation/design/`, test plans and requirements in
   `documentation/verification_and_validation/`. No source code in any chapter.
2. Create the file from its template in `documentation/templates/`. Keep the template's `##` section
   headings exactly as written (the documentation validator looks for them); number the `###`
   subsections beneath them (`### 1.`, `### 2.`).
3. Link it from the table above under the correct Part — the index drives both outputs.
4. Author diagrams as ```` ```mermaid ```` fences. A fence that fails to parse fails the build.
   Theory chapters may also embed animations from `documentation/animations/`
   (`python documentation/tools/generate-animations.py`); the site shows them animated, the PDF prints
   their `-frames.svg` strip, and a missing strip fails the build.
