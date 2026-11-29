# Tesla Head-Up Display

Tesla telemetry HUD for the **Waveshare ESP32-S3-Touch-AMOLED-2.41 Rev2.0**, using
ESP-IDF 5.4.4, LVGL 9.3 and a receive-only DashKit BLE client. This is the only
supported display and board revision. Both layouts render at native **600×450**.

Swipe left or right to switch between Minimalistic and Perspective. The latter reuses
the Model Y Juniper Stealth Grey assets from the Rive dashboard, with feathered
perspective lanes, occupied adjacent lanes and a bottom power/regen gauge.

Synthetic native 600×450 previews. Driving speed is 75 km/h; the limit is 80
unless shown as unrestricted. Autopilot is active only in its named row.

| State | Minimalistic | Perspective |
| --- | --- | --- |
| Park | ![Minimalistic Park](docs/images/comparison-minimalistic-park.png) | ![Perspective Park](docs/images/comparison-perspective-park.png) |
| Drive (speed limit 80) | ![Minimalistic Drive](docs/images/comparison-minimalistic-drive-80.png) | ![Perspective Drive](docs/images/comparison-perspective-drive-80.png) |
| Drive (no speed limit — Autobahn) | ![Minimalistic unrestricted](docs/images/comparison-minimalistic-drive-unrestricted.png) | ![Perspective unrestricted](docs/images/comparison-perspective-drive-unrestricted.png) |
| Drive + Autopilot | ![Minimalistic Autopilot](docs/images/comparison-minimalistic-drive-autopilot.png) | ![Perspective Autopilot](docs/images/comparison-perspective-drive-autopilot.png) |
| Drive + blind-spot car left | ![Minimalistic blind spot](docs/images/comparison-minimalistic-drive-blind-left.png) | ![Perspective blind spot](docs/images/comparison-perspective-drive-blind-left.png) |
| Drive + blind-spot car left + turn signal left | ![Minimalistic blind spot and turn](docs/images/comparison-minimalistic-drive-blind-left-turn-left.png) | ![Perspective blind spot and turn](docs/images/comparison-perspective-drive-blind-left-turn-left.png) |
| Drive + turn signal left | ![Minimalistic turn](docs/images/comparison-minimalistic-drive-turn-left.png) | ![Perspective turn](docs/images/comparison-perspective-drive-turn-left.png) |

## Build and flash

From the repository root on Windows:

```powershell
./scripts/flash.ps1 -BuildOnly
./scripts/flash.ps1 COM6 -Layout perspective -NoMonitor
```

Replace COM6 with the connected board's current port. `-Layout` chooses the initial
HUD; both remain available by touch. `-Mode normal` receives DashKit telemetry.
`-Mode demo` runs the ported DashPilot driving simulation without BLE.
`-Mode display_self_test` supplies diagnostic telemetry. Each layout/mode uses
an isolated build directory and sdkconfig. No firmware is uploaded with `-BuildOnly`.

## Simulator

```powershell
./scripts/simulate.ps1 --direct-view --preview-connected --preview-speed 75 --preview-speed-limit 50
./scripts/simulate.ps1 --direct-view --preview-perspective --preview-connected --preview-speed 75
```

Use `scripts/simulate.sh` on Linux/macOS. Mouse drags simulate horizontal swipes.
Omit `--direct-view` to preview projection mirroring. Add `--screenshot output.bmp`
to save a native 600×450 frame and exit. See `--help` for telemetry controls.

## Software checks

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
python -m unittest discover -s scripts/tests -v
```

Configure with `-DTESLA_HEADUP_BUILD_SIMULATOR=ON` for LVGL rendering and SDL tests.
Asset preparation uses `scripts/requirements-assets.txt`; run
`python scripts/generate_indicator_images.py --check` to verify generated descriptors.

The domain and application components are independent of hardware. DashKit BLE
notifications pass through the packet parser and Tesla decoder into the telemetry
store. Dashboard features consume snapshots. The shared `lvgl_dashboard` component
contains both canvases; `lvgl_rm690b0` handles the Waveshare panel and FT6336 touch.

See the [documentation index](docs/README.md), [hardware guide](docs/waveshare-amoled-241.md),
[BLE protocol integration](docs/dashkit-integration.md), and [testing guide](docs/testing.md).
Software previews do not validate optical fit or live vehicle signal semantics.
Third-party attributions are recorded in NOTICE and licenses/.
