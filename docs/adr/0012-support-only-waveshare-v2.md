# 0012: Support only Waveshare V2

Status: Accepted

The hardware baseline is Waveshare ESP32-S3-Touch-AMOLED-2.41 Rev2.0.
Remove other board profiles, transport drivers, target-specific assets and build
paths. Keep native 600×450 Minimalistic and Perspective, touch switching, SDL simulation,
normal BLE telemetry, demo and display self-test. Shared LVGL code lives in
`lvgl_dashboard`, independent of the RM690B0 hardware adapter.

This supersedes ADR 0010's display transport. Earlier ADR hardware descriptions
remain historical; current commands and wiring live in the board guide.
