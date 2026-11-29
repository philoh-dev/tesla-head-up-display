# Waveshare previews

The current previews below are direct-view native 600×450 simulator output,
using synthetic telemetry rather than live vehicle data.

Driving speed is 75 km/h; the limit is 80 except for the unrestricted row.
Autopilot is active only in its named row.

| State | Minimalistic | Perspective |
| --- | --- | --- |
| Park | ![Minimalistic Park](comparison-minimalistic-park.png) | ![Perspective Park](comparison-perspective-park.png) |
| Drive (speed limit 80) | ![Minimalistic Drive](comparison-minimalistic-drive-80.png) | ![Perspective Drive](comparison-perspective-drive-80.png) |
| Drive (no speed limit — Autobahn) | ![Minimalistic unrestricted](comparison-minimalistic-drive-unrestricted.png) | ![Perspective unrestricted](comparison-perspective-drive-unrestricted.png) |
| Drive + Autopilot | ![Minimalistic Autopilot](comparison-minimalistic-drive-autopilot.png) | ![Perspective Autopilot](comparison-perspective-drive-autopilot.png) |
| Drive + blind-spot car left | ![Minimalistic blind spot](comparison-minimalistic-drive-blind-left.png) | ![Perspective blind spot](comparison-perspective-drive-blind-left.png) |
| Drive + blind-spot car left + turn signal left | ![Minimalistic blind spot and turn](comparison-minimalistic-drive-blind-left-turn-left.png) | ![Perspective blind spot and turn](comparison-perspective-drive-blind-left-turn-left.png) |
| Drive + turn signal left | ![Minimalistic turn](comparison-minimalistic-drive-turn-left.png) | ![Perspective turn](comparison-perspective-drive-turn-left.png) |

Additional previews:

- [Minimalistic](waveshare-minimalistic.png)
- [Minimalistic with speed limit 80](waveshare-minimalistic-limit-80.png)
- [Minimalistic with speed limit 130](waveshare-minimalistic-limit-130.png)
- [Perspective](waveshare-perspective.png)
- [Perspective with speed limit 80](waveshare-perspective-limit-80.png)
- [Perspective with speed limit 130](waveshare-perspective-limit-130.png)
- [Perspective with no speed limit](waveshare-perspective-unrestricted.png)
- [Minimalistic with no speed limit](waveshare-minimalistic-unrestricted.png)
- [Occupied outer boundaries](waveshare-perspective-boundaries.png)
- [Park](waveshare-perspective-park.png)
- [Optical calibration reference](waveshare-optical-calibration.png)
- [Optical prewarp: panel output, visually confirmed on the bench combiner](waveshare-optical-trial.png)
- [Minimalistic with left warning](dashboard-minimalistic.png)
- [Perspective with left warning](dashboard-perspective-simulator.png)
- [Perspective with right warning](dashboard-perspective-right-signal.png)
- [Perspective without turn signals](dashboard-perspective-no-signal.png)
- [Regeneration](dashboard-perspective-recuperation.png)

Regenerate all simulator images using
`python scripts/update_readme_images.py <path-to-simulator>`.
The simulator also accepts `--preview-both-blind-spots`, `--preview-perspective`,
`--preview-speed`, `--preview-speed-limit` and `--screenshot output.bmp`.
Physical optics, brightness and motion must be assessed on the board.

The [real installation photo](lilygo-hud-installed-park.png) is preserved unchanged.
It documents an earlier hardware prototype and does not depict the current
Waveshare layout or establish validation of the new mechanical stack.
