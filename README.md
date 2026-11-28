# e-foc

[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=embedded-pro_e-foc&metric=alert_status&token=2d1b7ae361d044a96ba29c5afcbdb009cac319d2)](https://sonarcloud.io/summary/new_code?id=embedded-pro_e-foc)
[![Coverage](https://sonarcloud.io/api/project_badges/measure?project=embedded-pro_e-foc&metric=coverage&token=2d1b7ae361d044a96ba29c5afcbdb009cac319d2)](https://sonarcloud.io/summary/new_code?id=embedded-pro_e-foc)
[![Duplicated Lines (%)](https://sonarcloud.io/api/project_badges/measure?project=embedded-pro_e-foc&metric=duplicated_lines_density&token=2d1b7ae361d044a96ba29c5afcbdb009cac319d2)](https://sonarcloud.io/summary/new_code?id=embedded-pro_e-foc)
[![Vulnerabilities](https://sonarcloud.io/api/project_badges/measure?project=embedded-pro_e-foc&metric=vulnerabilities&token=2d1b7ae361d044a96ba29c5afcbdb009cac319d2)](https://sonarcloud.io/summary/new_code?id=embedded-pro_e-foc)

Field-oriented control (FOC) firmware for permanent-magnet motors (PMSM, BLDC with sinusoidal back-EMF) on
32-bit ARM Cortex-M microcontrollers, with the host tools to command, simulate and test it. Encoder-sensored,
commanded over CAN, heap-free, with a 20 kHz current loop.

## Features

### Control

- Torque, speed and position modes in one firmware image; the mode is selected over CAN and stored in NVM.
- Current loop at 20 kHz in an interrupt; speed and position loops at 1 kHz.
- Control laws selectable at run time:
  - current: PI, decoupled PI, deadbeat, sliding mode;
  - speed: PI, LQI, ADRC, two-degree-of-freedom;
  - position: cascade P, PID, LQR, LQI, two-degree-of-freedom.
- Clarke/Park transforms and space vector modulation with min-max common-mode injection.
- Quadrature encoder feedback with index search and multi-turn position tracking.

### Commissioning

- Encoder alignment and current-sensor offset calibration.
- Identification of resistance, inductance, flux linkage, friction and inertia; gains designed from the identified model.
- Dead-time and cogging-torque compensation.
- Calibration and settings persist in non-volatile memory.

### Protection and supervision

- Current, thermal, supply-voltage, travel and encoder-plausibility faults; fault history; status LEDs.
- Watchdog, processor-fault handling and CAN liveness and command timeouts.

### Communication and update

- FOC motor CAN contract ([e-foc-protocol](https://github.com/embedded-pro/e-foc-protocol)): up to eight nodes on one bus.
- Bootloader with signed upgrade packs, sent over CAN by the CAN Commander.

### Embedded constraints

- No heap, no exceptions and no recursion in production code; bounded containers from embedded-infra-lib.
- No virtual dispatch and no blocking calls on the current-loop path.
- Static cycle-budget check in CI: current loop ≤ 4500 cycles at 120 MHz (75 % of the control period).
- Hardware access only through `PlatformFactory` and the ports in `core/platform_abstraction/`.

### Verification

- **Unit tests**: GoogleTest, run on the host.
- **Model-in-the-loop**: the control-mode state machine and calibration services against a simulated plant on the host.
- **Software-in-the-loop**: the shipped firmware and bootloader in QEMU (Cortex-M4) against the same plant, driven over CAN.
- **Virtual motors**: the firmware application on the host, as nodes on a virtual CAN bus.
- **Hardware-in-the-loop**: Gherkin scenarios tagged `@hil` run on a real board.
- Reference motors for simulation: Teknic M-2310P-LN-04K and Anaheim BLY172S-24V-4000.

## Supported hardware

| Control board             | Power board        | Preset              |
|---------------------------|--------------------|---------------------|
| TI EK-TM4C1294XL          | E-FOC-HARDWARE     | `EK-TM4C1294XL`     |
| ST NUCLEO-G474RE          | E-FOC-HARDWARE     | `NUCLEO-G474RE`     |
| ST NUCLEO-H563ZI          | NXP FRDM-MC-LVPMSM | `NUCLEO-H563ZI`     |
| Emulated Cortex-M4 (QEMU) | Simulated plant    | `qemu-foc-sensored` |

The EK-TM4C1294XL and QEMU builds include the bootloader and CAN firmware upgrade; the NUCLEO builds do not.

## Getting Started

### Prerequisites

- CMake 3.25 or later and Ninja.
- ccache and Qt 6 (Core, Network, Widgets): the `host` preset always builds `tools/`.
- Arm GNU toolchain (`arm-none-eabi-gcc`) for the embedded presets.
- QEMU (`qemu-system-arm`) for software-in-the-loop tests.

The Dev Container (`.devcontainer/`) contains all of these.

### Build and test

```bash
git clone --recursive https://github.com/embedded-pro/e-foc.git
cd e-foc

cmake --preset host && cmake --build --preset host-Debug    # host build: tests, tools, virtual motor
ctest --preset host                                         # unit and model-in-the-loop tests

cmake --preset EK-TM4C1294XL && cmake --build --preset EK-TM4C1294XL-Debug
cmake --preset qemu-foc-sensored && cmake --build --preset qemu-foc-sensored-RelWithDebInfo
```

`ctest --preset host` does not run the integration scenarios. Run the software-in-the-loop suite directly:

```bash
QEMU_SIL_ELF=build/qemu-foc-sensored/targets/sync_foc_sensored/main/RelWithDebInfo/e_foc.sync_foc_sensored.main.elf \
  build/host/integration_tests/main/Debug/e_foc.integration_tests --mode sil integration_tests/features/ -t "@sil"
```

On the EK-TM4C1294XL, program `e_foc.bootloader.main.hex` and `e_foc.sync_foc_sensored.main.hex`.
The bootloader refuses every pack until a key set is injected; local builds use the public development keys
(`targets/bootloader/keys/development.keys`, see [bootloader design](documentation/design/bootloader.md)).

## Project Structure

```text
e-foc/
├── core/                       # Library code, no entry points
│   ├── foc/
│   │   ├── interfaces/         # FOC vocabulary and contracts
│   │   ├── transforms/         # Clarke/Park, space vector modulation
│   │   ├── math/               # Cogging feed-forward, travel limits
│   │   ├── current_loop/       # Current controllers
│   │   ├── speed_loop/         # Speed controllers
│   │   ├── position_loop/      # Position controllers
│   │   ├── selection/          # Heap-free run-time controller selection
│   │   ├── cascade/            # Cascade orchestration, gain design
│   │   ├── model/              # Simulation plant (host and QEMU only)
│   │   └── instantiations/     # Concrete wiring
│   ├── platform_abstraction/   # PlatformFactory, hardware ports, shared adapters
│   ├── state_machine/          # Lifecycle: Idle → Calibrating → Ready ⇄ Enabled, Fault
│   ├── services/               # Calibration, identification, NVM, CLI, faults, LEDs
│   ├── can/                    # Firmware side of the FOC motor CAN category
│   └── supervision/            # Run-time plausibility monitors
├── targets/
│   ├── sync_foc_sensored/      # Motor control application
│   ├── hardware_test/          # Board bring-up application
│   ├── bootloader/             # Bootloader application and development keys
│   └── platform_implementations/  # host, qemu, ti, st, motor_boards, Cortex-M support
├── integration_tests/          # Gherkin scenarios (@sil, @hil, @virtual) and model-in-the-loop tests
├── motor_parameters/           # Reference motors and plant presets
├── tools/
│   ├── can_commander/          # CAN Commander GUI and installers
│   ├── virtual_motor/          # Virtual motor engine and app
│   ├── hardware_bridge/        # Terminal/CAN/serial bridge for the HIL runner
│   └── hil/                    # HIL bench scripts
├── infra/                      # Submodules
│   ├── embedded-infra-lib/     # Bounded containers, build helpers, bootloader package
│   ├── numerical-toolbox/      # PID, filters, numerical math
│   ├── can-lite/               # CAN protocol stack
│   ├── e-foc-protocol/         # FOC motor CAN wire contract, server and client
│   ├── e-foc-hardware/         # Power board design
│   └── hal/                    # ST and TI hardware abstraction layers
└── documentation/              # Architecture, design, theory, verification and validation
```

## How to Run the Desktop Tools

The CAN Commander and the hardware bridge have Qt-based GUIs. Since the development environment runs inside a Dev Container, an X server on the host machine is required to display the GUI.

### Host Setup

#### Windows

1. Install [VcXsrv](https://sourceforge.net/projects/vcxsrv/) (free) or [X410](https://x410.dev/) from the Microsoft Store.
2. Launch VcXsrv with the following settings:
   - **Multiple windows**
   - **Start no client**
   - **Disable access control** (checked)
3. Open the project in VS Code and reopen in the Dev Container.

#### Linux

1. Allow Docker containers to access your X server:

   ```bash
   xhost +local:docker
   ```

2. Open the project in VS Code and reopen in the Dev Container.

> **Note:** The Dev Container sets `DISPLAY=host.docker.internal:0.0` to forward GUI windows over TCP.
> On Linux, if you prefer Unix socket forwarding, you can override `DISPLAY` to `:0` inside the container and add a bind mount for `/tmp/.X11-unix`.

### Build & Run

Inside the Dev Container terminal:

```bash
cmake --preset host
cmake --build --preset host-Debug
```

Run the CAN Commander:

```bash
./build/host/tools/can_commander/main/Debug/e-foc-can-commander
```

### The shared UI library

The desktop tools render through [ui-cpp](https://github.com/embedded-pro/ui-cpp),
fetched at configure time and pinned in `CMakeLists.txt` to an exact commit. Consuming a
newer ui-cpp is a deliberate edit to that pin, reviewed like any other change, rather than
something a fresh configure does on its own; changing it re-fetches on the next configure.

To build against a local ui-cpp working tree instead of the pinned commit, which is what
makes bisecting across the two repositories possible:

```bash
cmake --preset host -DFETCHCONTENT_SOURCE_DIR_UI=/path/to/ui-cpp
```

### Troubleshooting

| Problem                         | Solution                                                                           |
|---------------------------------|------------------------------------------------------------------------------------|
| `cannot open display`           | Ensure the X server is running on the host and "Disable access control" is enabled |
| Black window or no rendering    | Set `LIBGL_ALWAYS_INDIRECT=1` (already configured in the Dev Container)            |
| Windows firewall blocks display | Allow VcXsrv (`vcxsrv.exe`) through the Windows firewall for private networks      |

### Virtual motors

A virtual motor runs the e-foc application on the development machine against the simulated motor plant,
as one node on a virtual CAN bus ([design](documentation/design/virtual-motor.md)). The e-foc Virtual
Motor app ([design](documentation/design/tool-virtual-motor.md)) hosts the bus, starts and stops motors,
changes their load, disturbance torque and sensor noise while they run, and shows their currents,
voltages, mechanics and supply on scopes, with full-rate triggered captures that save as CSV, along
with the modulation hexagon, the turning rotor and the encoder's error, and runs disturbance profiles
written in its Profile editor or loaded from a file:

```bash
./build/host/tools/virtual_motor/app/main/Debug/e-foc-virtual-motor-app
```

Add a motor, then connect the CAN Commander to `virtual:default` and command it as a board. A motor can
also run headless, hosting the bus itself:

```bash
./build/host/tools/virtual_motor/engine/Debug/e-foc-virtual-motor --host-bus --node 1 --plant teknic
```

Further motors join the same bus with their own `--node`; `--plant anaheim` selects the other reference
motor, `--factory-fresh` starts with erased memory and `--calibrated` with the calibration a bench run on
its plant would store. `--help` lists every option. A virtual motor keeps
its memory in `virtual-motor-<bus>-<node>.nvm` in its working directory, so it stays calibrated between
runs; `--memory` names another file in that directory.

## Releases

Each [release](https://github.com/embedded-pro/e-foc/releases) carries:

| Asset                                                          | Content                                                                                                                                                                                                                                                                                                                                                                            |
|----------------------------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `e_foc-firmware-<board>-<tag>.tar.gz`                          | `e_foc-firmware-<board>-<application>-<tag>.elf` and `.hex` of every application built for the board, and its `.upgrade` pack where the board has a bootloader. For the EK-TM4C1294XL the `.hex` images are ready to flash: `bootloader` and `sync_foc_sensored`, programmed together, and `hardware_test`, which is linked standalone and replaces the bootloader when programmed |
| `e_foc-source-<tag>.tar.gz`                                    | the complete source with every submodule (GitHub's own source archives omit them)                                                                                                                                                                                                                                                                                                  |
| `e_foc-can_commander-*`                                        | desktop tools for Linux and Windows (see below)                                                                                                                                                                                                                                                                                                                                    |
| `e_foc-documentation-<tag>.zip`                                | `eFocDesign.pdf`, the complete design booklet, and every document as a PDF in `design/`, `theory/` and `verification_and_validation/`                                                                                                                                                                                                                                              |
| `e_foc-firmware-EK-TM4C1294XL-sync_foc_sensored-<tag>.upgrade` | the signed upgrade pack the CAN Commander sends to an EK-TM4C1294XL over CAN; also in the board archive, and published on its own because released CAN Commanders find it by this name                                                                                                                                                                                             |

Configuring a build from the source archive still downloads the dependencies CMake declares with
`FetchContent` (such as `ui-cpp` and GoogleTest).

### Verifying a download

Every release asset carries a build-provenance attestation, signed through [Sigstore](https://www.sigstore.dev/)
by the release workflow that built it, which proves
the file was built from this repository by GitHub Actions. The release workflow verifies the attestation of the
installers, the EK-TM4C1294XL firmware archive and the upgrade pack before it uploads them. Check one with the
[GitHub CLI](https://cli.github.com/):

```bash
gh attestation verify e_foc-can_commander-<tag>-windows-x86_64-setup.exe --repo embedded-pro/e-foc
```

Once code signing is enabled for the project (see [`.github/signpath/README.md`](.github/signpath/README.md)), the Windows
CAN Commander executable and installer are also Authenticode-signed, so Windows shows the publisher instead of
*Unknown publisher*.

## CAN Commander

**e-foc CAN Commander** commands and monitors the e-foc motor controllers on one CAN bus — up to eight,
each addressed by its node ID. Every controller whose heartbeat is seen gets its own tab (you can also add
one by node ID) with start/stop, control mode, a setpoint knob (torque in A, speed in rpm, position in
degrees), loop bandwidths, telemetry and identified parameters; an overview row keeps every motor's state
and faults in view, and one always-visible **EMERGENCY STOP ALL** (`Esc`) reaches every motor. When a motor
refuses a command because of its state, a dialog says what makes it operational again and offers that step.

Each controller needs its own node ID. On the EK-TM4C1294XL, fit the board-ID jumpers on PK0–PK2 (to
ground; PK0 is bit 0): with the default configuration a board answers as node 1 + its board ID, so
boards jumpered 0–7 become nodes 1–8. Jumpers are read at reset only.

### Supported CAN adapters

| Adapter                          | Linux             | Windows                            | Interface name                     |
|----------------------------------|-------------------|------------------------------------|------------------------------------|
| SocketCAN devices                | Yes               | —                                  | `can0`                             |
| CANable and other slcan adapters | Yes               | Yes                                | `slcan:/dev/ttyACM0`, `slcan:COM3` |
| candleLight (gs_usb firmware)    | Through SocketCAN | Yes, no driver to install          | `candleLight:1`                    |
| PEAK PCAN-USB                    | Through SocketCAN | Yes, with the PEAK driver package  | `PCAN:1`                           |
| Kvaser                           | Through SocketCAN | Yes, with the Kvaser CANlib driver | `Kvaser:0`                         |
| Virtual motors on this machine   | Yes               | Yes                                | `virtual:default`                  |

On Linux, slcan needs the user in the `dialout` group (`sudo usermod -aG dialout $USER`, then log in again).

### Install

Download the installer for your platform from the [latest release](https://github.com/embedded-pro/e-foc/releases/latest):

| Platform             | Asset                                                | Install                                                         |
|----------------------|------------------------------------------------------|-----------------------------------------------------------------|
| Windows x86-64       | `e_foc-can_commander-<tag>-windows-x86_64-setup.exe` | Run it; start from *Start → e-foc CAN Commander*                |
| Debian/Ubuntu x86-64 | `e_foc-can_commander-<tag>-linux-x86_64.deb`         | `sudo apt install ./e_foc-can_commander-<tag>-linux-x86_64.deb` |

The `.deb` is built on Ubuntu 24.04 and needs a distribution of that generation or newer. Portable archives
(`.zip`, `.tar.gz`) remain available. On Linux, bring a SocketCAN interface up first, e.g.
`sudo ip link set can0 up type can bitrate 1000000`. `e-foc-can-commander --version` prints the installed
version without opening a window (on Windows, run it from a console).

Both installers also install the e-foc Virtual Motor app (`e-foc-virtual-motor-app`, *e-foc Virtual Motor*
in the Start or applications menu) and its virtual motor program (`e-foc-virtual-motor`); the CAN Commander
starts the app from Motor → Launch Virtual Motor….

### Issue log, bug reports and updates

- Every session writes an issue log (UTC timestamps, rotated at 1 MiB, three files) to
  `~/.local/share/e-foc/CAN Commander/logs` on Linux or `%LOCALAPPDATA%\e-foc\CAN Commander\logs` on Windows.
  *Help → Open Log Folder* opens it.
- *Help → Report Issue* opens a pre-filled GitHub issue with the version, OS and recent log lines for you
  to review and submit.
- At startup and every 24 hours the tool checks the latest GitHub release and shows a banner when a newer
  version exists. *Install Update…* downloads the installer, checks it against the SHA-256 digest GitHub
  records for the asset, then installs it and restarts — after Windows asks for permission, or after your
  password on Linux.
  Installing waits until the CAN bus is disconnected. Portable archives get a download link instead. Turn the
  checks off with *Help → Check for Updates Automatically* or `--no-update-check`.

### Build the installers locally

```bash
cmake --preset host && cmake --build build/host --config Release --target e_foc.tool.can_commander
cpack --config build/host/tools/can_commander/installer/CPackConfig.cmake -C Release -G DEB   # Linux
cpack --config build/tools/can_commander/installer/CPackConfig.cmake -C Release -G NSIS        # Windows, NSIS on PATH
```

Design: [documentation/design/tool-can-commander.md](documentation/design/tool-can-commander.md).

## Documentation

The documentation is also published at <https://embedded-pro.github.io/e-foc/> and as PDFs with each release.

| Folder                                                                         | Content                                                             |
|--------------------------------------------------------------------------------|---------------------------------------------------------------------|
| [architecture/](documentation/architecture/system.md)                          | System structure and deployment                                     |
| [design/](documentation/design/)                                               | One document per component: control loops, services, CAN, tools     |
| [theory/](documentation/theory/README.md)                                      | Motor physics, FOC, control laws, estimation, sensing               |
| [verification_and_validation/](documentation/verification_and_validation/)     | Integration testing, software-in-the-loop, requirements             |
| [performance-optimization/](documentation/performance-optimization/README.md)  | Cycle budgets, assembly analysis                                    |

Development rules: [AGENTS.md](AGENTS.md).

## License

This project is licensed under the e-foc Non-Commercial License. Commercial use is not permitted without prior written permission from the project owner. See the [LICENSE](LICENSE) file for details.

Third-party components and submodules keep their own license terms as documented in their respective directories.
