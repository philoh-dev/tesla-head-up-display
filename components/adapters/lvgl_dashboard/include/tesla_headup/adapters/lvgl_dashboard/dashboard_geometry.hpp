#pragma once

namespace tesla_headup::platform {
// Additional physical panel clearance below either HUD's existing footer.
inline constexpr int additional_bottom_margin = 50;
// Translate the driving content in native panel pixels. The footer stays anchored.
inline constexpr int driving_content_offset_y = 20;
// Keep the speed group clear of the combiner's upper visible edge after warping.
inline constexpr int speed_group_top_clearance = 20;
// Shared footer-row center on the native 600x450 panel (Perspective baseline).
inline constexpr int footer_row_center_y = 322;
} // namespace tesla_headup::platform
