# Dashboard

Both `true_hud` and `road_scene` render on the Waveshare V2's native 600×450
canvas. They share feature outputs and telemetry freshness behavior. The initial
layout is configurable; single-finger horizontal swipes switch at runtime without
changing the telemetry session. Output mirroring belongs to the panel/SDL adapter.

True HUD centers a large Inter speed value with unit, a speed-limit sign above,
corner arrows, blind-spot warnings and a bottom battery/gear/status row. Its
power/regen gauge fills from the center, gray for consumption and green for regeneration.
The speed-limit circle follows the horizontal center of the speed unit, with its
top edge aligned to the visible top of the current speed digits. Its
digits are centered using their visible bounds, including after startup and
changes between one-, two- and three-digit values. The footer has 50 pixels of
additional bottom clearance. Both layouts lower the speed group and speed-limit
sign by 20 pixels to keep them clear of the combiner's upper edge with optical
correction enabled.

Road Scene uses the approved Model Y Juniper Stealth Grey artwork from the Rive
dashboard. Speed and speed limit stay at the top. The entire road/vehicle group
sits 36 physical pixels lower inside its driving region. The composition starts
at the top. The road projection is 256 pixels tall (reduced from 306), with
vehicle positions following that shorter depth scale and sprite proportions
unchanged. The footer starts at y=301 with height 54, leaving a 95-pixel bottom
gap (the original 45 plus 50 additional pixels). Its power
gauge stays 300 px wide and is 9 px tall, centered vertically with the battery
percentage and gear row (panel y=322). The Autopilot badge is centered above
the speed unit beside the current speed, with an 8-pixel gap above the unit's
visible text. It follows the unit as digit widths change and hides with the
speed in Park.

Perspective inner dividers use four long, feathered dashes plus a horizon sample,
with speed/direction-dependent motion. Each dash reveals a fixed tapered lane
silhouette; its slope and width at a given depth no longer change with dash
phase. Outer occupied-lane boundaries use one
continuous tapered silhouette, avoiding stacked integer-width strokes. Normal
dividers are white, Autopilot colors them blue, and a matching turn signal plus
occupied blind spot colors the relevant divider red. Outer boundaries remain gray.
Park hides lane markings and adjacent vehicles and selects the parked car asset.
Both layouts hide the current speed, its unit, and the entire power/regen track
while a fresh P gear is rendered. They return when leaving Park or when P is
no longer rendered.
Only a fresh rendered P observation selects Park. Missing speed stops animation;
session/freshness behavior remains in the telemetry application layer.

Both layouts already use a shared AMOLED pixel orbit: the entire composition
moves within ±2 pixels every four minutes, beginning centered at boot. Exposed
edges repaint black. The orbit runs before optical correction and mirroring,
so it also shifts corrected output. Software checks cover two complete cycles
for each layout with correction on and off. This reduces concentrated static
pixel wear; it does not guarantee prevention of burn-in.

Inter tabular digits, fixed widgets and initialization-time image unpacking avoid
per-frame allocation. The Rive 800×480 coordinate reference is mapped to native
600×450 geometry; it is not an additional hardware target. Image scaling applies
only to individual approved sprites, with native font sizes for readable text.

The features emit text, symbols, edge warnings, power and battery through the
DashboardCanvas port. `lvgl_dashboard` implements the views and layout facade.
The simulator uses exactly these canvases and mouse drags to exercise switching.
See [preview images](images/README.md) and [software checks](testing.md).
