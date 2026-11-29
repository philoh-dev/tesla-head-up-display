# Waveshare previews

The current previews below are direct-view native 600×450 simulator output,
using synthetic telemetry rather than live vehicle data.

- [True HUD](waveshare-true-hud.png)
- [Road Scene](waveshare-road-scene.png)
- [Occupied outer boundaries](waveshare-road-scene-boundaries.png)
- [Park](waveshare-road-scene-park.png)
- [Optical calibration reference](waveshare-optical-calibration.png)
- [Optical prewarp: panel output, visually confirmed on the bench combiner](waveshare-optical-trial.png)
- [True HUD with left warning](dashboard-true-hud.png)
- [Road Scene with left warning](dashboard-road-scene-simulator.png)
- [Road Scene with right warning](dashboard-road-scene-right-signal.png)
- [Road Scene without turn signals](dashboard-road-scene-no-signal.png)
- [Regeneration](dashboard-road-scene-recuperation.png)

Regenerate all simulator images using
`python scripts/update_readme_images.py <path-to-simulator>`.
The simulator also accepts `--preview-both-blind-spots`, `--preview-road-scene`,
`--preview-speed`, `--preview-speed-limit` and `--screenshot output.bmp`.
Physical optics, brightness and motion must be assessed on the board.

The [real installation photo](lilygo-hud-installed-park.png) is preserved unchanged.
It documents an earlier hardware prototype and does not depict the current
Waveshare layout or establish validation of the new mechanical stack.
