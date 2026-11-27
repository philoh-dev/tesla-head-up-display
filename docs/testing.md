# Testing

Host tests cover packet parsing, signal decoding, telemetry freshness/session
reset, dashboard features, BLE state transitions, settings and the demo source.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
python -m unittest discover -s scripts/tests -v
```

For both native 600×450 HUD layouts and SDL output, configure a separate build
with `-DTESLA_HEADUP_BUILD_SIMULATOR=ON`. CTest includes both layout smoke tests,
canvas geometry, RGB565 output/mirroring, swipes, repeated layout changes,
prepared-image ownership and asset decompression. Repeated identical telemetry
must cause no transfers in either HUD; missing outputs must clear retained state.
Border background pixels must remain exact RGB565 zero with either output mirror.
The demo is checked over three loops for continuous speed, Park/Reverse/Drive
transitions, assist state, freshness and limits. CI also runs host UBSan and
builds both initial layouts in normal, demo and display-self-test firmware modes.

The Python tooling suite validates the sole board profile, isolated flash plans,
invalid options, asset integrity and the firmware size checker. Install optional
asset dependencies with `scripts/requirements-assets.txt` to run image checks.
`python scripts/generate_indicator_images.py --check` checks committed descriptors.

Build target firmware with `./scripts/flash.ps1 -BuildOnly`; the launcher enforces
the existing 1,179,648-byte firmware budget before any upload. No flash is part of
a host test. Use the actual connected port only when an upload is requested.

Software verification does not establish physical panel timings, luminance,
optical alignment, long-running stability or live vehicle signal meanings.
Touch and rendering have previously been exercised on the Rev2.0 board. Repeat
hardware smoke checks after deployment and validate BLE with a real DashKit.
