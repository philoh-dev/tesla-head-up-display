# Waveshare display adapter

The sole hardware adapter is `components/adapters/lvgl_rm690b0`, for the
Waveshare ESP32-S3-Touch-AMOLED-2.41 Rev2.0. See the
[board guide](waveshare-amoled-241.md) for pins and build commands.

`components/adapters/lvgl_dashboard` owns the native 600×450 LVGL canvases,
image storage and pixel orbit. Both Minimalistic and Perspective are always compiled;
the layout setting chooses only the initial view. A stable facade forwards
telemetry rendering and replaces the active canvas after a valid swipe.
The application re-renders its current snapshot after switching.

The RM690B0 uses 40 MHz QSPI, a 20-line internal DMA RGB565 buffer and synchronous
transfers. Byte order and optional horizontal projection mirroring are applied
at the output boundary. The V2 TCA9554 resets the OLED and touch controller.
FT6336 touch is polled at address 0x38 every 20 ms. A single-finger horizontal
swipe travels at least 70 px, with at most 60 px vertical movement in 1.5 seconds;
it switches once on release. Taps and multitouch do not switch layouts.

The SDL simulator uses the same canvases, native 600×450 RGB565 and optional
output mirroring. It models touch with mouse drags and exports native BMPs.
It does not emulate QSPI timing, panel brightness or physical touch wiring.

Perspective maps the Rive artwork's 800×480 reference coordinates to native
panel geometry. That reference space is not a selectable display target.
Native fonts avoid whole-scene resampling. Lane animation batches updates
into two narrow strips to stay within LVGL's invalidation queue.
Both layouts retain unchanged widgets and skip identical text, style and image
writes. Only outputs omitted from the completed feature frame are hidden. This
preserves stale-data cleanup while avoiding transient hide/show redraws. The
road-wide fade is sampled once; animation and refresh have a 20 ms budget.
Compressed road assets are unpacked once while a Perspective consumer owns them,
released on teardown, and shared safely during layout transitions.
