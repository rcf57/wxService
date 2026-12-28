# wxService

`wxService` is a cross-platform template and framework that simplifies the development of long-running background applications using **wxWidgets**. It allows the same codebase to run as:

- A native **Windows Service**
- A **Linux daemon** (supporting both **systemd** and **SysV init.d**)
- A standard interactive console application

The project integrates the wxWidgets application lifecycle (`wxAppConsole`, `wxEntry`, `wxInitializer`) with platform-specific service management, allowing developers to focus on application logic rather than service infrastructure.

---

## Credits

This project is based on the **SrvLib** library by **Tomenz**:

https://github.com/Tomenz/SrvLib

The original service wrapper and platform abstraction layer (included in `SrvLib/` under the MIT License) have been adapted and extended to integrate seamlessly with the wxWidgets application lifecycle while preserving the original design philosophy.

Many thanks to **Tomenz** for making this project possible.

---

## Features

- Cross-platform support (Windows Service, Linux daemon, interactive console)
- Modern C++17 implementation
- Native wxWidgets integration (`wxAppConsole` / `wxThread`)
- Clean thread lifecycle management
- Graceful shutdown handling
- Signal-safe service termination
- Interactive console mode for debugging (`CTRL+E` to exit)
- Cross-platform command-line parsing using `wxCmdLineParser`

---

## Project Structure & Customization

To adapt `wxService` to your own project:

- **`wxService.h` / `wxService.cpp`** — Set your service name (`AppName`), description (`AppDescription`), and custom command-line options (`myCmdLineDesc`), then start and stop your application logic inside `ServiceApp::OnInit()` and `ServiceApp::OnExit()`.
- **`WorkerThread.h`** — Contains `SampleWorkerThread`, a demonstration `wxThread` that writes a heartbeat to `service_worker.log`. Replace this with your own worker threads or event-driven components.
- **`SwitchValidator.h` / `SwitchValidator.cpp`** — Validates and orders mutually exclusive Windows service control switches.
- **`SrvLib/`** — Modified subset of `Tomenz/SrvLib` handling OS service/daemon lifecycle integration (see [`SrvLib/README.md`](SrvLib/README.md)).

---

## Command Line Options

### Common Options

| Option | Description |
|---|---|
| `-t`, `--console` | Run as a normal console application. |
| `-h`, `--help` | Show command-line help. |

### Windows-only Options

| Option | Description |
|---|---|
| `-i`, `--install` | Install the application as a Windows Service. |
| `-r`, `--remove` | Remove the installed service. |
| `-a`, `--auto` | Enable automatic startup during installation. |
| `-s`, `--start` | Start the installed service. |
| `-x`, `--stop` | Stop the running service. |
| `-p`, `--pause` | Pause the running service. |
| `-u`, `--continue` | Resume a paused service. |

---

## Quick Start (Console Mode)

For debugging or quick testing without installing a system service, launch the application in interactive console mode.

**Windows:**

```cmd
wxService.exe -t
```

**Linux:**

```bash
./wxService -t
```

Press `CTRL+E` to gracefully stop the console loop and exit.

The sample worker writes periodic heartbeat entries to `service_worker.log` in the executable directory.

---

## Building

### Requirements

- CMake 3.13 or newer
- C++17 compatible compiler
- wxWidgets 3.2 or newer

For Visual Studio 2026, CMake 4.2 or newer is required to use the corresponding CMake generator.

### Windows

Tested on Windows 11 with:

- Visual Studio 2017 (Win32 and x64)
- Visual Studio 2026 (Win32 and x64)

Make sure the `WXWIN` environment variable points to your wxWidgets root directory.

By default, CMake uses `%WXWIN%/lib/vc_dll`. If you use another layout, such as `vc_x64_dll` or static libraries, pass `-DwxWidgets_LIB_DIR=...` to CMake.

**Build with Visual Studio 2017:**

```cmd
mkdir build
cd build

cmake -G "Visual Studio 15 2017" -A x64 ..
cmake --build . --config Release
```

**Build with Visual Studio 2026:**

```cmd
mkdir build
cd build

cmake -G "Visual Studio 18 2026" -A x64 ..
cmake --build . --config Release
```

For 32-bit builds, replace `-A x64` with `-A Win32`.

The executable is generated in:

```text
build/bin/Release/wxService.exe
```

### Linux

Tested on Ubuntu running under WSL (64-bit), using GCC and wxWidgets 3.2.

**Install the development package:**

```bash
sudo apt install libwxgtk3.2-dev
```

**Build:**

```bash
mkdir build
cd build

cmake -DCMAKE_BUILD_TYPE=Release ..
make
```

The executable is generated in:

```text
build/bin/wxService
```

### macOS

macOS compatibility has not been tested yet. The codebase may be portable with minor platform-specific adjustments, but this has not been verified.

---

## Linux Service Installation

### systemd

Create a unit file at `/etc/systemd/system/myService.service` and customize the paths and user for your environment:

```ini
[Unit]
Description=My wxService Daemon
After=network.target

[Service]
Type=forking
ExecStart=/usr/local/bin/wxService
Restart=on-failure
# User=myuser

[Install]
WantedBy=multi-user.target
```

Reload systemd, enable the service at boot, and manage it using the following commands:

```bash
sudo systemctl daemon-reload
sudo systemctl enable myService.service
sudo systemctl start myService.service
```

To stop the service:

```bash
sudo systemctl stop myService.service
```

### SysV init.d

For SysV-based systems, create an init script at `/etc/init.d/myService`.

Customize `DAEMON`, `NAME`, and `USER` as needed.

Make the script executable:

```bash
sudo chmod +x /etc/init.d/myService
```

**Typical commands:**

```bash
sudo /etc/init.d/myService start
sudo /etc/init.d/myService stop
sudo /etc/init.d/myService restart
sudo /etc/init.d/myService reload
sudo /etc/init.d/myService status
```

---

## Design Goals

`wxService` aims to provide a minimal yet flexible foundation for building background applications with wxWidgets, while hiding the platform-specific details required to implement native services on both Windows and Linux.

The framework intentionally keeps the service layer lightweight so that applications can share the same core logic regardless of the execution mode.

---

## License

`wxService` is distributed under `MIT License — Copyright (c) 2020–2026 Claudio Fabiano Rossato`.

See [`LICENSE`](LICENSE).

The modified SrvLib components in `SrvLib/` remain under the original MIT License.

See [`SrvLib/LICENSE`](SrvLib/LICENSE).
