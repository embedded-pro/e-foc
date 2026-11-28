# Desktop tools

The CAN Commander, the Virtual Motor app and the hardware bridge have Qt GUIs. Since the development environment runs inside a Dev Container, an X server on the host machine is required to display the GUI.

## Host Setup

### Windows

1. Install [VcXsrv](https://sourceforge.net/projects/vcxsrv/) (free) or [X410](https://x410.dev/) from the Microsoft Store.
2. Launch VcXsrv with the following settings:
   - **Multiple windows**
   - **Start no client**
   - **Disable access control** (checked)
3. Open the project in VS Code and reopen in the Dev Container.

### Linux

1. Allow Docker containers to access your X server:

   ```bash
   xhost +local:docker
   ```

2. Open the project in VS Code and reopen in the Dev Container.

> **Note:** The Dev Container sets `DISPLAY=host.docker.internal:0.0` to forward GUI windows over TCP.
> On Linux, if you prefer Unix socket forwarding, you can override `DISPLAY` to `:0` inside the container and add a bind mount for `/tmp/.X11-unix`.

## Build & Run

Inside the Dev Container terminal:

```bash
cmake --preset host
cmake --build --preset host-Debug
```

Run the CAN Commander:

```bash
./build/host/tools/can_commander/main/Debug/e-foc-can-commander
```

## The shared UI library

The desktop tools render through [ui-cpp](https://github.com/embedded-pro/ui-cpp),
fetched at configure time and pinned in `CMakeLists.txt` to an exact commit. Consuming a
newer ui-cpp is a deliberate edit to that pin, reviewed like any other change, rather than
something a fresh configure does on its own; changing it re-fetches on the next configure.

To build against a local ui-cpp working tree instead of the pinned commit, which is what
makes bisecting across the two repositories possible:

```bash
cmake --preset host -DFETCHCONTENT_SOURCE_DIR_UI=/path/to/ui-cpp
```

## Troubleshooting

| Problem                         | Solution                                                                           |
|---------------------------------|------------------------------------------------------------------------------------|
| `cannot open display`           | Ensure the X server is running on the host and "Disable access control" is enabled |
| Black window or no rendering    | Set `LIBGL_ALWAYS_INDIRECT=1` (already configured in the Dev Container)            |
| Windows firewall blocks display | Allow VcXsrv (`vcxsrv.exe`) through the Windows firewall for private networks      |

Tool guides: [CAN Commander](can_commander/README.md), [Virtual Motor](virtual_motor/README.md).
