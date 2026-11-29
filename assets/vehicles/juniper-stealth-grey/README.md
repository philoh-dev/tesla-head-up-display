# Model Y Juniper Stealth Grey

`source/` contains byte-for-byte copies of the approved PNGs from the local
`tesla-hud-rive-dashboard/assets/vehicle/model-y-juniper-stealth-grey/approved/`
directory. `source-sha256.json` records their hashes. The sources include the
elevated rear ego view, Park view, grey/red adjacent vehicles and Autopilot badge.

The source project's CREDITS.md describes these as generated illustrative
artwork guided by the user's vehicle-display photos, rather than official Tesla
renders. Tesla names and designs remain the property of their respective owners.

Prepare the derivatives using `python scripts/prepare_juniper_assets.py` and
generate the compressed RGB565A8 descriptors using
`python scripts/generate_indicator_images.py`. Pillow is required. Preparation
preserves alpha, uses Lanczos resizing and mirrors the adjacent vehicle for the
right lane. It does not recolor or synthesize artwork.

Perspective follows the Rive Juniper composition in reference 800×480
coordinates, mapped to native pixel positions on the Waveshare 600×450 surface.
The composition starts at the top and leaves 95 pixels below the footer.
Its road projection is compressed vertically to 256 pixels while sprite sizes
and proportions remain unchanged. The ego is prepared at 88×108 pixels and
displayed at 66×81 panel pixels; the badge is 44×43 panel pixels. The
lane geometry uses the source `road_projection_cache.py` values: 86–398 vertical
range, 86–166 lane width, and 10.365 metres per animation cycle. The supplied
live dashboard photo (`29712.jpg`) refines the visible treatment to four long
dashes plus the entering sample, a 0.72 dash ratio, a 1.25 perspective exponent,
and feathered ends on each stroke. Occupied outer boundaries are
solid; indicating toward an occupied lane turns its inner markings and car red.
The power bar remains 300 panel pixels wide and is now 9 pixels tall. The footer
keeps its 54-pixel height; the battery, percentage, gear and badge are enlarged
within it. Speed-limit rings remain red while
Autopilot controls lane styling.

Cruise set speed, odometer and phone battery are omitted because this client's
dashboard output does not currently expose them. Values shown in screenshots
come from simulator telemetry.
