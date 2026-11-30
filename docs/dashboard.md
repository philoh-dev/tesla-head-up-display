# Dashboard

Both `minimalistic` and `perspective` render on the Waveshare V2's native 600×450
canvas. They share feature outputs and telemetry freshness behavior. The initial
layout is configurable; single-finger horizontal swipes switch at runtime without
changing the telemetry session. Output mirroring belongs to the panel/SDL adapter.

The fused CAN speed-limit field reserves raw 31 for NONE and raw 0 for unknown.
NONE is a distinct fresh no-limit state, shown as a white disc with a thin outer
border, inset dark ring and five slim diagonal stripes in both layouts. The
72-pixel sign uses a 1-pixel outer border, 2-pixel inset ring and 2-pixel stripes.
It is never scaled to
numeric 155. Unknown, stale or unavailable telemetry hides the sign. The HUD
uses the vehicle's explicit NONE status; it does not infer road type or country.
Regression checks cover every packed byte, including upper flag bits, and
numeric/no-limit/unknown transitions in both layouts.

Minimalistic centers a large Inter speed value with unit at the top, a speed-limit sign above the unit,
corner arrows, blind-spot warnings and a bottom battery/gear/status row. Its
power/regen gauge fills from the center, gray for consumption and green for regeneration.
The speed-limit circle follows the horizontal center of the speed unit, with its
top edge anchored to the fixed speed-digit envelope, so different digits cannot
move the sign vertically. Its
digits are centered using their visible bounds, including after startup and
changes between one-, two- and three-digit values. Minimalistic matches Perspective's
72-pixel sign, 8-pixel numeric ring and 26-pixel Inter Semibold numerals, and
uses the same refined no-limit drawing. Its existing active-Autopilot blue
numeric ring remains available. The footer has 50 pixels of
additional bottom clearance. Minimalistic places the visible digit top and sign at
the 37-pixel safe inset. Both layouts center the footer row at panel y=322;
Minimalistic's blind-spot indicators are centered in the gap below the turn arrows
and above the footer. Perspective
adds 20 pixels of speed-group top clearance for the optical correction.

Perspective uses the approved Model Y Juniper Stealth Grey artwork from the Rive
dashboard. Speed and speed limit stay at the top. Perspective uses 26-pixel
Inter Semibold speed-limit digits inside its unchanged 72-pixel circle.
The entire road/vehicle group
sits 36 physical pixels lower inside its driving region. The composition starts
at the top. The road projection is 256 pixels tall (reduced from 306), with
vehicle positions following that shorter depth scale and sprite proportions
unchanged. The footer starts at y=301 with height 54, leaving a 95-pixel bottom
gap (the original 45 plus 50 additional pixels). Its power
gauge stays 300 px wide and is 9 px tall, centered vertically with the battery
percentage and gear row (panel y=322).
Both layouts share the Minimalistic battery indicator, centered on the footer row.
Perspective places it 18 px from the left edge to match the speed-limit sign’s
right margin. Minimalistic uses a 37 px inset. Its 44×18-pixel body has a 3-pixel
terminal and a 40-pixel fill that turns amber at 20% or below. The white Inter
Medium 18 percentage starts 58 px from the indicator’s left edge.
The Autopilot badge is centered above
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
Park hides lane markings and adjacent vehicles. Both layouts show the same
parked-car asset at the same position and scale, and hide the speed-limit sign.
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
