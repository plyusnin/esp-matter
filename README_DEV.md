# ESP32-C6 Matter-over-Thread Sleep Sensor

Development environment for a low-power Matter ICD (Intermittently Connected Device) on ESP32-C6 using ESP-IDF + esp-matter, running in a VS Code Dev Container.

## Features

- **Matter-over-Thread** with ICD/SED (Sleepy End Device) behavior
- **Internal temperature sensor** exposed as Matter Temperature Measurement cluster
- **OTA-capable** boot flow with Matter OTA Requestor
- **Dev Container** for consistent build environment
- **USB passthrough** from Windows via WSL2 + usbipd

## Quick Start

1. Open this folder in VS Code
2. Click "Reopen in Container" when prompted
3. Attach USB device (see below)
4. Run task: `IDF: Set Target esp32c6`
5. Run task: `IDF: Build`
6. Run task: `IDF: Flash + Monitor`

## Prerequisites (Windows)

### 1. Install WSL2

```powershell
wsl --install
```

### 2. Install Docker Desktop

Download from https://www.docker.com/products/docker-desktop/  
Enable WSL2 backend in settings.

### 3. Install usbipd-win

```powershell
winget install usbipd
```

Or download from: https://github.com/dorssel/usbipd-win/releases

### 4. Install VS Code Extensions

- **Remote - Containers** (ms-vscode-remote.remote-containers)
- **WSL** (ms-vscode-remote.remote-wsl)

## USB Passthrough (Windows → WSL2 → Container)

### Step 1: Identify Device

Open **PowerShell as Administrator**:

```powershell
usbipd list
```

Look for your ESP32-C6. Common entries:
- `USB JTAG/serial debug unit` (built-in USB on ESP32-C6)
- `CP210x` or `CH340` (external USB-UART adapter)

Note the **BUSID** (e.g., `2-3`).

### Step 2: Bind Device

First-time only (persists across reboots):

```powershell
usbipd bind --busid 2-3
```

### Step 3: Attach to WSL

```powershell
usbipd attach --wsl --busid 2-3 --auto-attach
```

The `--auto-attach` flag will automatically reattach when device reconnects.

### Step 4: Verify in Container

Inside the dev container terminal:

```bash
# Check dmesg for device
dmesg | tail -20

# List serial ports
ls -la /dev/ttyACM* /dev/ttyUSB* 2>/dev/null
```

ESP32-C6 built-in USB typically appears as `/dev/ttyACM0`.

### Step 5: Configure Port

Edit `.vscode/settings.json` if needed:

```json
"idf.port": "/dev/ttyACM0"
```

## Build & Flash

### Using VS Code Tasks

Press `Ctrl+Shift+P` → "Tasks: Run Task":

| Task | Description |
|------|-------------|
| `IDF: Set Target esp32c6` | Configure for ESP32-C6 (run once) |
| `IDF: Build` | Compile firmware |
| `IDF: Flash` | Flash to device |
| `IDF: Monitor` | Serial output (Ctrl+] to exit) |
| `IDF: Flash + Monitor` | Flash and monitor |
| `IDF: Menuconfig` | Configuration menu |
| `IDF: Erase Flash` | Factory reset |

### Using Terminal

```bash
cd /workspaces/SleepSensor/app
source /opt/espressif/esp-idf/export.sh
idf.py set-target esp32c6
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

### Note: VS Code "Select a Kit" (compiler) prompt

If you click a CMake Tools **Build** button/status item, VS Code may prompt you to **Select a Kit** (a host compiler like GCC/Clang). This project is built with **ESP-IDF's toolchain via `idf.py`**, not your host compiler.

- Prefer running the VS Code tasks: `IDF: Set Target esp32c6` and `IDF: Build`.
- If you do see the kit picker, you can usually pick **Unspecified** (or just cancel) and then use the IDF tasks instead.

## Commissioning the Device

1. Flash and open monitor
2. Device stays active for 10 minutes after boot for commissioning
3. Look for the QR code URL or manual pairing code in logs:
   ```
   CHIP:SVR: SetupQRCode: [MT:Y3.13OTB00KA0648G00]
   CHIP:SVR: Manual pairing code: [34970112332]
   ```
4. Commission using:
   - **Apple Home** (scan QR code)
   - **Google Home** (scan QR code)
   - **chip-tool**: `chip-tool pairing code-thread 1 hex:<dataset> MT:Y3.13OTB00KA0648G00`

## Matter OTA Updates

### Build OTA Image

The build automatically generates a Matter OTA image:

```
app/build/sleep_sensor.ota
```

### OTA Configuration

- OTA Requestor is enabled by default
- Device will check for updates from Matter OTA Provider
- Partitions: `ota_0` (running) + `ota_1` (update) + `otadata`

## Low-Power (ICD) Behavior

This device operates as a **Matter ICD (Intermittently Connected Device)**:

- **LIT Mode** (Long Idle Time): Sleeps between check-ins
- **Slow Polling Interval**: 5000ms (configurable)
- **Fast Polling Interval**: 200ms (during active communication)
- **Active Mode Duration**: 10000ms after activity

During commissioning, the device stays awake to complete the process.

## Temperature Sensor

The internal chip temperature sensor is exposed as:
- **Endpoint 2**: Temperature Measurement Cluster (0x0402)
- **Updates**: Every 30 seconds while active
- **Units**: 0.01 °C (Matter standard)

Monitor output shows:
```
Chip temperature: 28.45 °C (Matter value: 2845)
```

## Troubleshooting

### Monitor shows `waiting for download` and then hangs

If you see something like:

```
rst:0x15 (USB_UART_HPSYS),boot:0x66 (DOWNLOAD...)
waiting for download
```

That is the ESP32-C6 ROM bootloader. The chip is in **download mode**, so it will sit there waiting for a flashing tool.

Things to try:

- **Make sure BOOT is not held down** (or any strapping pin forcing download mode), then press **RESET**.
- Start monitor without toggling reset lines:
   ```bash
   cd /workspaces/SleepSensor/app
   source /opt/espressif/esp-idf/export.sh
   idf.py -p /dev/ttyACM0 monitor --no-reset
   ```
- If you were using `flash monitor`, try splitting it so the monitor doesn’t reset the chip again:
   ```bash
   idf.py -p /dev/ttyACM0 flash
   idf.py -p /dev/ttyACM0 monitor --no-reset
   ```

If the device boots successfully but you still see no logs, check the next section (console output may be on UART0).

### Monitor is silent after flashing (no logs)

By default, this project’s **primary console output is configured for UART0**, not the built-in USB Serial/JTAG port.

So it’s possible the device is booting fine, but `idf.py monitor -p /dev/ttyACM0` won’t show application logs.

Options:

- Attach a USB-UART adapter to UART0 pins and monitor that port.
- Or switch the console output to USB Serial/JTAG in `idf.py menuconfig`:
   - **Component config → ESP System Settings → Channel for console output** → select **USB Serial/JTAG**
   - Rebuild + reflash.

### ESP-IDF extension says "CMakeLists.txt not found in project directory /workspaces/SleepSensor"

The ESP-IDF VS Code extension runs commands relative to the **opened folder**. In this repo, the ESP-IDF project root is the [app/CMakeLists.txt](app/CMakeLists.txt) folder, not the repo root.

- Use the provided tasks (they run with `cwd` set to `app/`).
- Or open the `app/` folder as your VS Code workspace when using ESP-IDF extension commands like **Set Target**.

### "Permission denied" on /dev/ttyACM0

Inside container:
```bash
chmod 666 /dev/ttyACM0
```

Or add user to dialout group (persistent):
```bash
usermod -aG dialout vscode
```

### OpenOCD fails with `libusb_open() failed with LIBUSB_ERROR_NO_DEVICE`

OpenOCD (ESP USB-JTAG) uses `libusb`, which requires the USB device nodes under `/dev/bus/usb` to be visible **inside the container**.

- Verify inside the container:
   ```bash
   ls -la /dev/bus/usb/*/* 2>/dev/null | head
   ```
- If `/dev/bus/usb` is missing/empty, rebuild the devcontainer **after** attaching the device to WSL with `usbipd`.

This repo's devcontainer is configured to bind-mount `/dev` into the container (see [.devcontainer/devcontainer.json](.devcontainer/devcontainer.json)).

### Device disappears after reconnect

Use `--auto-attach` when attaching:
```powershell
usbipd attach --wsl --busid 2-3 --auto-attach
```

### Wrong port (ttyACM0 vs ttyUSB0)

- ESP32-C6 built-in USB → `/dev/ttyACM0`
- External USB-UART adapter → `/dev/ttyUSB0`

Check with:
```bash
dmesg | grep tty
```

### Build fails: ESP_MATTER_PATH not set

Ensure you're running inside the dev container. The variable is set in:
- `devcontainer.json` (containerEnv)
- `/etc/profile.d/esp-matter.sh`

### Flash fails: "No serial data received"

1. Check USB connection
2. Hold BOOT button while pressing RESET
3. Try flashing again

### Container can't see USB device

1. Ensure Docker Desktop uses WSL2 backend
2. Verify device is attached: `usbipd list` (should show "Attached")
3. Restart the container

### Monitor shows garbage

Wrong baud rate. ESP-IDF defaults to 115200. If you see garbage:
```bash
idf.py -p /dev/ttyACM0 -b 115200 monitor
```

## Project Structure

```
SleepSensor/
├── .devcontainer/
│   └── devcontainer.json     # Dev container configuration
├── .vscode/
│   ├── settings.json         # VS Code settings
│   ├── tasks.json            # Build/flash tasks
│   ├── extensions.json       # Recommended extensions
│   └── keybindings.sample.json
├── app/                      # ESP-IDF project
│   ├── CMakeLists.txt
│   ├── partitions.csv        # OTA partition table
│   ├── sdkconfig.defaults    # Default config for ESP32-C6
│   └── main/
│       ├── CMakeLists.txt
│       ├── app_main.cpp      # Application entry point
│       ├── app_driver.cpp    # Temperature sensor driver
│       └── idf_component.yml # Component dependencies
├── README_DEV.md             # This file
├── KEYBINDINGS.md
└── esp32c6-matter-icd.code-workspace
```

## Resources

- [ESP-Matter Documentation](https://docs.espressif.com/projects/esp-matter/en/latest/)
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/v5.2.1/)
- [Matter Specification](https://csa-iot.org/developer-resource/specifications-download-request/)
- [usbipd-win](https://github.com/dorssel/usbipd-win)
