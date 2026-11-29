# First flash and recovery

Use ESP-IDF 5.4.4 and the Waveshare Rev2.0 board. From the repository root:

```powershell
./scripts/flash.ps1 -BuildOnly
./scripts/flash.ps1 COM6 -Layout perspective -Mode demo -NoMonitor
./scripts/flash.ps1 COM6 -Layout minimalistic -Mode normal
```

Replace COM6 with the board's current serial port. The launcher builds and checks
firmware size before uploading. `-BuildOnly` never uploads; `-DryRun` prints the
plan without running it. `-NoMonitor` exits after upload. Exit the monitor with Ctrl+].
The default board is `waveshare_241_v2`; no other board profile is accepted.
Each layout/mode has its own `build-flash-waveshare_241_v2-<layout>-<mode>/sdkconfig`.

`normal` uses DashKit BLE, `demo` runs the 90-second DashPilot driving loop without
BLE, and `display_self_test` uses synthetic diagnostic telemetry. Both HUDs are
included in all modes, and a horizontal swipe switches between them.

If the serial port disappears, reconnect with a USB data cable. If necessary,
hold BOOT, tap RESET, release BOOT, then enumerate ports again. A disconnected
port cannot be flashed. Do not assume the COM number remains unchanged.

For an activated ESP-IDF shell, the equivalent build is:

```sh
idf.py -C firmware -B ../build-firmware -DTESLA_HEADUP_BOARD_PROFILE=waveshare_241_v2 -DTESLA_HEADUP_DASHBOARD_LAYOUT=perspective -DTESLA_HEADUP_FIRMWARE_MODE=normal build
```

The adapter logs FPS, frame time and transfer traffic every five seconds.
Use the [BLE guide](ble-connection.md) for pairing and connection-state diagnostics.
