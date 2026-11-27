# Hardware

The supported stack is the bare **Waveshare ESP32-S3-Touch-AMOLED-2.41 Rev2.0**,
600×450 AMOLED with integrated ESP32-S3, 16 MB flash, 8 MB PSRAM and FT6336 touch.
The PCB revision must be Rev2.0. Other boards and display transports have been removed.
See [pins and firmware](waveshare-amoled-241.md).

The mechanical target uses an 85 mm optical throw, approximately 28.95° display
tilt and a 34 mm pedestal. The bare board footprint is 61.6×44.7×11.5 mm. A flat
90° USB-C plug exits the bottom with no more than 4.5 mm lift into a rear floor tunnel.

The five ASA modules are a 102 mm-wide base/optical deck, rear cowl body,
snap-on front bezel, keyed lower hinge pedestal and 48×10.5×5.5 mm upper clamp.
Assembly uses a 126×68 mm combiner with a 25×16×10.5 mm center hinge block,
two 6.5 mm O-rings, three M3×10 mm bottom screws and two M3×12 mm clamp screws.
Mechanical fit, pivot clearance, optical alignment and sunlight readability
require validation with the actual printed parts, cable and combiner.

Display rendering, touch and horizontal layout switching have been exercised
on the V2 board. Live vehicle telemetry, BLE/display coexistence, endurance and
installed optics remain separate validation work.
