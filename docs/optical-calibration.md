# Combiner distortion calibration

The current housing uses the vertical fit in `calibration/combiner-29904.json`
and a centered horizontal taper. The top border uses 84.498454% of panel
width and the bottom uses full width, targeting a 3% wider reflected bottom
at the viewpoint in photo 29906. Both dashboard layouts use this profile.
The 29977 measurements below document the earlier housing.

The curved combiner can bend reflected content near its edges. Geometric
compensation requires a measured inverse mapping at the intended viewing
position. A handheld photo of normal HUD content cannot reliably determine
that mapping. The profile fitted to photo 29977 was visually confirmed by the
user with the corrected grid in photo 29981. Firmware now enables it by default
for both Minimalistic and Perspective. This remains a single-view calibration.
The smaller HUD footprint and increased bottom clearance keep content farther
from the rim, but do not constitute optical calibration.

The dedicated `optical_calibration` firmware mode displays a static reference
pattern covering the entire native 600×450 panel. It has 48 labeled intersections
and a border five pixels inside the panel. BLE and touch layout switching are
disabled in this mode. Normal and demo startup remain unchanged.

```powershell
./scripts/flash.ps1 -Mode optical_calibration -NoOpticalCorrection -BuildOnly
./scripts/flash.ps1 COM6 -Mode optical_calibration -NoOpticalCorrection -NoMonitor
```

Replace COM6 with the board's current port. For a software preview:

```powershell
./scripts/simulate.ps1 --calibration-grid --direct-view --screenshot .cache/optical-grid.bmp
```

![Unwarped calibration reference](images/waveshare-optical-calibration.png)

Mount the display and combiner in their final positions, with their final tilt
and throw. Photograph the entire reflected grid from the intended driver's eye
position against a plain dark background. Keep the camera and glass still and
include every labeled intersection and the border. A dark background separates the reflected test pattern
from objects visible through the glass. Use the same viewing position
for subsequent checks. A change in mounting angle or eye position may require
another calibration; software cannot change the physical glass outline or
recover content clipped outside the reflective area.

Columns A–H have source x coordinates `20 + 80 * column` (column 0–7). Rows 1–6
have y coordinates `25 + 80 * row` (row 0–5). The cyan cross marks `(300,225)`.
The unmirrored reference has A on the left; the hardware mirrors its output
for the combiner. Compensation runs at the common output boundary so both
layouts, artwork and text receive the same correction before mirroring.

## Profile from photo 29977

The measured intersections and fit are stored in
[`calibration/combiner-29977.json`](../calibration/combiner-29977.json).
Only 37 visible intersections were usable; the hand obscures part of the
lower-left grid. The second photo (29981) and user confirmation establish a
visual improvement at this bench viewing position, rather than a numerical
measurement of remaining distortion. Final vehicle mounting and other eye
positions still require validation.

A best-fit projective transform removes camera perspective for fitting only;
it is not applied as a keystone correction. A smooth vertical quadratic models
the remaining bow. No horizontal correction is applied. Vertical residual RMS
is 4.09 logical pixels before fitting, 1.23 after fitting, and 1.47 with each
point held out in turn. These are model estimates from one photograph, not
measurements of improvement in a corrected reflection.

To reproduce the fit with Python and NumPy:

```powershell
python -m pip install -r scripts/requirements-optics.txt
python scripts/fit_optical_profile.py calibration/combiner-29977.json
```

Flash the corrected grid and photograph it again from the same fixed eye position,
with every corner unobstructed:

```powershell
./scripts/flash.ps1 COM6 -Mode optical_calibration -OpticalCorrection -NoMonitor
```

The following preview is the deliberately bowed **panel output**, not a
prediction or photograph of the corrected reflection. The outer border may
clip where the mapping requires pixels outside the physical panel.

![Trial panel prewarp](images/waveshare-optical-trial.png)

The simulator accepts `--calibration-grid --optical-correction --direct-view`.
The firmware retains a 540,000-byte RGB565 source frame in PSRAM and resamples
vertically with bilinear interpolation, preserving black. Dirty regions are
expanded and merged before transfer; mirroring happens after compensation.
Software checks cover interpolation, partial updates, bounds and mirroring.
An 18-second Perspective driving-demo run on the board reported 20.6–20.8 FPS
after the first interval (19.0 FPS), compared with roughly 30 FPS previously
without correction. This is a short cruise sample, not a full-cycle or Minimalistic
benchmark. Builds with correction disabled allocate no correction framebuffer.

Both layouts use the same correction at the display output, including when
switching with a swipe. Use `-NoOpticalCorrection` to explicitly disable it on
the next build and flash, or `-DTESLA_HEADUP_OPTICAL_CORRECTION=OFF` with CMake.
The simulator retains an explicit `--optical-correction` flag so direct panel
layout previews can remain unwarped. Calibration mode does not receive telemetry.

Return to the driving demo after taking the calibration photo:

```powershell
./scripts/flash.ps1 COM6 -Layout perspective -Mode demo -NoMonitor
```
