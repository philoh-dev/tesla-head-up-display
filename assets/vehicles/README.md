# Vehicle artwork

The current Perspective uses only the approved Model Y Juniper Stealth Grey assets.
See [source provenance and sizes](juniper-stealth-grey/README.md).
`scripts/prepare_juniper_assets.py` creates prepared PNGs and
`scripts/generate_indicator_images.py` creates losslessly compressed LVGL descriptors
in `components/adapters/lvgl_dashboard/assets/perspective_images.cpp`.
Image ownership is reference-counted across layout transitions.
