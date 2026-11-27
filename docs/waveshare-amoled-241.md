# Waveshare AMOLED 2.41

The Waveshare ESP32-S3-Touch-AMOLED-2.41 adapter drives the RM690B0 over 40 MHz
QSPI at 600×450 in landscape. It shares the True HUD canvas, telemetry and DashKit
BLE client with both dashboard layouts. Both True HUD and Road Scene are included;
swipe left or right with one finger to switch when you release it. The current
telemetry remains available across switches. Road Scene keeps the driving
region's original proportions. Its composition starts at the top, placing the
45-pixel spacer below the footer instead of above the HUD.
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
seconds. On the connected V2 board, Drive-mode measurements improved from
3–3.5 FPS to 24–25 FPS while cruising, about 21 FPS while turning, and 19–20 FPS
while braking. Average cruising frame time fell from roughly 270 ms to 19 ms,
and transfer traffic from 232 KB to 45 KB per frame. These are software refresh
measurements from the DashPilot demo, not optical panel scan measurements.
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
The regular `normal` mode connects to DashKit.
`-Mode demo` runs the DashPilot 90-second driving loop at 10 Hz without BLE,
including alternating turns, blind spots, braking/regeneration, a stop and
acceleration. It starts in Drive and does not exercise Park or Reverse.
Steering, traffic lights and other DashPilot fields without a HUD output are
not rendered. Both HUDs remain available by swiping.
`-Layout` selects the initial HUD; either layout remains available by swiping.

```powershell
./scripts/flash.ps1 COM7 -Board waveshare_241_v2 -Mode display_self_test -NoMonitor
./scripts/flash.ps1 COM6 -Board waveshare_241_v2 -Layout road_scene -Mode demo -NoMonitor
```

## Simulator and preview

The SDL simulator uses the same LVGL layout and native 600×450 pixels.

```powershell
./scripts/simulate.ps1 --direct-view
./scripts/simulate.ps1 --direct-view --preview-road-scene
./scripts/simulate.ps1 --direct-view --preview-connected --preview-speed 88 --preview-speed-limit 100 --preview-right-turn-signal --preview-both-blind-spots --screenshot .cache/waveshare-true-hud.bmp
```

On Linux/macOS, use `./scripts/simulate.sh` with the same arguments.
Omit `--direct-view` to preview the horizontally mirrored projector output.
Screenshot mode renders once and exits. Interactive mode supports the existing
telemetry controls. Drag left or right with the left mouse button to simulate a
swipe on the Waveshare surface. `--preview-road-scene` starts on Road Scene.

![True HUD on the Waveshare 600×450 surface](images/waveshare-true-hud.png)

![Road Scene on the Waveshare 600×450 surface](images/waveshare-road-scene.png)

![Juniper Park view on the Waveshare surface](images/waveshare-road-scene-park.png)

## Mechanical stack

The supplied mechanical target is the bare 61.6×44.7×11.5 mm board, a bottom
90° USB-C plug with 4.5 mm clearance, an 85 mm optical throw, approximately
28.95° display tilt, and a 34 mm combiner pedestal. These dimensions describe
the intended housing fit and require assembly validation with the purchased
board, cable and combiner. The firmware does not apply an optical warp.

Rendering and physical touch swipes have been exercised on the V2 board.
BLE coexistence, luminance and installed optics still require hardware validation.
The software simulator cannot measure luminance, optical alignment or fit.
