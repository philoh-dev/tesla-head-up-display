#pragma once
#include "lvgl.h"

namespace tesla_headup::platform {
// Full-panel reference pattern, independent of HUD margins. No warp is applied.
// Returns an opaque overlay owned by the active LVGL screen.
[[nodiscard]] lv_obj_t* create_optical_calibration_grid(lv_display_t& display) noexcept;
} // namespace tesla_headup::platform
