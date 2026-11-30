# Waveshare AMOLED 2.41

The Waveshare ESP32-S3-Touch-AMOLED-2.41 adapter drives the RM690B0 over 40 MHz
QSPI at 600×450 in landscape. It shares the Minimalistic canvas, telemetry and DashKit
BLE client with both dashboard layouts. Both Minimalistic and Perspective are included;
swipe left or right with one finger to switch when you release it. The current
telemetry remains available across switches. Both layouts add 50 pixels of
bottom clearance. Perspective's composition starts at the top, with its road
projection shortened to 256 pixels and a 95-pixel gap below the footer.
Its Juniper Stealth Grey composition reuses the approved Rive-dashboard artwork,
with fading perspective lanes, occupied outer boundaries and a footer power bar.
The live Rive reference photo guides the long, feathered dash treatment.
Outer boundaries use one continuous tapered silhouette to avoid steps from
stacking strokes of different integer widths.
Footer contents are enlarged inside the existing 54-pixel region; the power bar remains
300 pixels wide and is 9 pixels tall.
The Waveshare layout renders directly at 600×450 using presized fonts. The road
animation batches invalidations into two lane strips, avoiding both whole-scene
resampling and LVGL's full-panel fallback when its invalidation queue fills.
The USB log reports rendering FPS, frame time and transfer traffic every five
seconds. A repeatable on-board demo comparison measured 29–30 FPS while cruising
(previously 24–25), 28 FPS through the turn (previously 20–21), and 28–30 FPS
during braking. The optimized run kept Perspective selected throughout. Rendering
handler time averaged 28–30 ms, including about 4 ms of transfer, with roughly
46–54 KB sent per moving frame. Both layouts now skip unchanged widgets; identical
complete telemetry causes no transfer in host checks. The road fade is cached,
and animation/display refresh have a 20 ms budget. This is a scheduling budget,
not a claim of 50 measured FPS. These are software rendering/transfer measurements
from the DashPilot demo, not optical panel scan measurements.
When stopped, the road animation pauses and refreshes only follow value changes.
The display starts with black controller
RAM and uses command-based AMOLED brightness. Projection mirroring reverses
complete RGB565 pixels and the partial-update address window.

## Rev2.0 wiring

Only the Rev2.0 PCB is supported. The profile selects 16 MB QIO flash,
8 MB octal PSRAM and LVGL's C-library allocator.

| Signal | V2 |
| --- | --- |
| QSPI CS / clock | GPIO9 / GPIO10 |
| QSPI D0 / D1 / D2 / D3 | GPIO11 / 12 / 13 / 14 |
| I2C SDA / SCL | GPIO47 / GPIO48 |
| AMOLED reset | TCA9554 EXIO0 |
| Touch reset | TCA9554 EXIO1 |

The adapter uses a 24 KB internal DMA buffer and synchronous transfers. FT6336
touch shares I2C at 0x38 and is polled every 20 ms. A single-finger horizontal
swipe of at least 70 px within 1.5 seconds switches once on release. Taps,
vertical gestures and multitouch are ignored. Touch switching has been exercised
on the V2 board. RTC, IMU and SD are outside this display adapter.

The reset map and landscape setting follow the manufacturer's references.
[Waveshare board revisions](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.41),
[reference source revision](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.41-V2/tree/e76efcd688b2f57ce9497af994698b4cde311761).

## Build and flash

From the repository root on Windows, build the V2 firmware.

```powershell
./scripts/flash.ps1 -Board waveshare_241_v2 -BuildOnly
```

To flash a connected board, supply its serial port and omit `-BuildOnly`.
Use `-Mode display_self_test` to exercise the display with synthetic telemetry.
It starts synthetic telemetry immediately, without a black-level startup sequence.
HUD background borders test as exact RGB565 zero in both direct and mirrored
simulator output. Software pixel checks do not measure physical light emission.
The regular `normal` mode connects to DashKit.
`-Mode demo` runs the DashPilot 90-second driving loop at 10 Hz without BLE,
including alternating turns, blind spots, braking/regeneration and acceleration.
Each loop parks at 68–72 seconds, reverses at up to 6 km/h at 72–78 seconds,
then accelerates forward in Drive. Autopilot is inactive in Park and Reverse.
Steering, traffic lights and other DashPilot fields without a HUD output are
not rendered. Both HUDs remain available by swiping.
`-Layout` selects the initial HUD; either layout remains available by swiping.

```powershell
./scripts/flash.ps1 COM7 -Board waveshare_241_v2 -Mode display_self_test -NoMonitor
./scripts/flash.ps1 COM6 -Board waveshare_241_v2 -Layout perspective -Mode demo -NoMonitor
```

## Simulator and preview

The SDL simulator uses the same LVGL layout and native 600×450 pixels.

```powershell
./scripts/simulate.ps1 --direct-view
./scripts/simulate.ps1 --direct-view --preview-perspective
./scripts/simulate.ps1 --direct-view --preview-connected --preview-speed 88 --preview-speed-limit 100 --preview-right-turn-signal --preview-both-blind-spots --screenshot .cache/waveshare-minimalistic.bmp
```

On Linux/macOS, use `./scripts/simulate.sh` with the same arguments.
Omit `--direct-view` to preview the horizontally mirrored projector output.
Screenshot mode renders once and exits. Interactive mode supports the existing
telemetry controls. Drag left or right with the left mouse button to simulate a
swipe on the Waveshare surface. `--preview-perspective` starts on Perspective.

![Minimalistic on the Waveshare 600×450 surface](images/waveshare-minimalistic.png)

![Perspective on the Waveshare 600×450 surface](images/waveshare-perspective.png)

![Juniper Park view on the Waveshare surface](images/comparison-perspective-park.png)

## Mechanical stack

The supplied mechanical target is the bare 61.6×44.7×11.5 mm board, a bottom
90° USB-C plug with 4.5 mm clearance, an 85 mm optical throw, approximately
28.95° display tilt, and a 34 mm combiner pedestal. These dimensions describe
the intended housing fit and require assembly validation with the purchased
board, cable and combiner. Both HUD layouts enable the single-view optical
correction visually confirmed with the bench calibration grid. Final vehicle
mounting and other viewing positions still require validation. Use
`-NoOpticalCorrection` when flashing to disable it.
The dedicated [optical calibration mode](optical-calibration.md) provides a
full-panel reference grid for measuring distortion at a fixed viewing position.

Rendering and physical touch swipes have been exercised on the V2 board.
BLE coexistence, luminance and installed optics still require hardware validation.
The software simulator cannot measure luminance, optical alignment or fit.
