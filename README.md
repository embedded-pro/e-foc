# e-foc

[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=embedded-pro_e-foc&metric=alert_status&token=2d1b7ae361d044a96ba29c5afcbdb009cac319d2)](https://sonarcloud.io/summary/new_code?id=embedded-pro_e-foc)
[![Coverage](https://sonarcloud.io/api/project_badges/measure?project=embedded-pro_e-foc&metric=coverage&token=2d1b7ae361d044a96ba29c5afcbdb009cac319d2)](https://sonarcloud.io/summary/new_code?id=embedded-pro_e-foc)

Field-oriented control (FOC) firmware for PMSM and BLDC motors on ARM Cortex-M microcontrollers, with host
tools to command, simulate and test it.

- Torque, speed and position control with selectable control laws; 20 kHz current loop, no heap.
- Encoder-sensored; self-commissioning (alignment, offsets, R, L, flux linkage, friction, inertia).
- Commanded over CAN; signed firmware updates through a bootloader.
- Tested by unit, model-in-the-loop, software-in-the-loop (QEMU) and hardware-in-the-loop tests.

## Supported hardware

| Control board    | Power board        | Preset          |
|------------------|--------------------|-----------------|
| TI EK-TM4C1294XL | E-FOC-HARDWARE     | `EK-TM4C1294XL` |
| ST NUCLEO-G474RE | E-FOC-HARDWARE     | `NUCLEO-G474RE` |

The `E-FOC-G474` preset builds for the drive board with the controller on it. That board does not exist yet,
and the firmware lacks its over-voltage trip, gate-supply trip and power-stage temperature limit.

The `NUCLEO-H563ZI` preset builds against platform stubs. Do not connect a motor: its power stage cut does nothing.

## Build

Requires CMake 3.25+, Ninja, ccache, Qt 6 and the Arm GNU toolchain. The Dev Container has all of them.

```bash
git clone --recursive https://github.com/embedded-pro/e-foc.git && cd e-foc
cmake --preset host && cmake --build --preset host-Debug && ctest --preset host
cmake --preset EK-TM4C1294XL && cmake --build --preset EK-TM4C1294XL-Debug
```

## Tools

- [CAN Commander](tools/can_commander/README.md): commands and monitors up to eight motors on one CAN bus.
- [Virtual Motor](tools/virtual_motor/README.md): runs the firmware on the host against a simulated motor, on a
  virtual CAN bus.

To run the GUI tools from the Dev Container, see [tools/README.md](tools/README.md).
Release assets and how to verify them: [RELEASES.md](RELEASES.md).

## Documentation

<https://embedded-pro.github.io/e-foc/>, or [documentation/](documentation/). Development rules: [AGENTS.md](AGENTS.md).

## License

e-foc Non-Commercial License: commercial use needs written permission from the owner. See [LICENSE](LICENSE).
Submodules and third-party components keep their own licenses.
