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
changes between one-, two- and three-digit values.

Road Scene uses the approved Model Y Juniper Stealth Grey artwork from the Rive
dashboard. Speed and speed limit stay at the top. The entire road/vehicle group
sits 36 physical pixels lower inside its driving region. The composition starts
at the top, with the former 45-pixel top spacer below its footer. The footer starts
at y=351 with height 54; enlarged content fits inside it. Its power
gauge stays 300 px wide and is 9 px tall.

Perspective inner dividers use four long, feathered dashes plus a horizon sample,
with speed/direction-dependent motion. Outer occupied-lane boundaries use one
continuous tapered silhouette, avoiding stacked integer-width strokes. Normal
dividers are white, Autopilot colors them blue, and a matching turn signal plus
occupied blind spot colors the relevant divider red. Outer boundaries remain gray.
Park hides lane markings and adjacent vehicles and selects the parked car asset.
Only a fresh rendered P observation selects Park. Missing speed stops animation;
session/freshness behavior remains in the telemetry application layer.

Inter tabular digits, fixed widgets and initialization-time image unpacking avoid
per-frame allocation. The Rive 800×480 coordinate reference is mapped to native
600×450 geometry; it is not an additional hardware target. Image scaling applies
only to individual approved sprites, with native font sizes for readable text.

The features emit text, symbols, edge warnings, power and battery through the
DashboardCanvas port. `lvgl_dashboard` implements the views and layout facade.
The simulator uses exactly these canvases and mouse drags to exercise switching.
See [preview images](images/README.md) and [software checks](testing.md).
