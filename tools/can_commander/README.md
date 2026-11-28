# CAN Commander

**e-foc CAN Commander** commands and monitors the e-foc motor controllers on one CAN bus — up to eight,
each addressed by its node ID. Every controller whose heartbeat is seen gets its own tab (you can also add
one by node ID) with start/stop, control mode, a setpoint knob (torque in A, speed in rpm, position in
degrees), loop bandwidths, telemetry and identified parameters; an overview row keeps every motor's state
and faults in view, and one always-visible **EMERGENCY STOP ALL** (`Esc`) reaches every motor. When a motor
refuses a command because of its state, a dialog says what makes it operational again and offers that step.

Each controller needs its own node ID. On the EK-TM4C1294XL, fit the board-ID jumpers on PK0–PK2 (to
ground; PK0 is bit 0): with the default configuration a board answers as node 1 + its board ID, so
boards jumpered 0–7 become nodes 1–8. Jumpers are read at reset only.

## Supported CAN adapters

| Adapter                          | Linux             | Windows                            | Interface name                     |
|----------------------------------|-------------------|------------------------------------|------------------------------------|
| SocketCAN devices                | Yes               | —                                  | `can0`                             |
| CANable and other slcan adapters | Yes               | Yes                                | `slcan:/dev/ttyACM0`, `slcan:COM3` |
| candleLight (gs_usb firmware)    | Through SocketCAN | Yes, no driver to install          | `candleLight:1`                    |
| PEAK PCAN-USB                    | Through SocketCAN | Yes, with the PEAK driver package  | `PCAN:1`                           |
| Kvaser                           | Through SocketCAN | Yes, with the Kvaser CANlib driver | `Kvaser:0`                         |
| Virtual motors on this machine   | Yes               | Yes                                | `virtual:default`                  |

On Linux, slcan needs the user in the `dialout` group (`sudo usermod -aG dialout $USER`, then log in again).

## Install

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

## Issue log, bug reports and updates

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

## Build the installers locally

```bash
cmake --preset host && cmake --build build/host --config Release --target e_foc.tool.can_commander
cpack --config build/host/tools/can_commander/installer/CPackConfig.cmake -C Release -G DEB   # Linux
cpack --config build/tools/can_commander/installer/CPackConfig.cmake -C Release -G NSIS        # Windows, NSIS on PATH
```

Design: [tool-can-commander.md](../../documentation/design/tool-can-commander.md).
