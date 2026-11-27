# Inter typography

The Waveshare layouts use Inter tabular digits. Font sources and OFL licenses
are stored here. The current generated LVGL fonts are Regular 160 (True HUD),
Regular 83 and Semibold 30 (Road Scene), Medium 18/24 and Semibold 18.

`scripts/generate_inter_fonts.py` instances the variable font, maps tabular digits
before rasterization and calls lv_font_conv 1.5.3. Generated C assets live in
`components/adapters/lvgl_dashboard/assets`. Fonts render at native panel sizes.
