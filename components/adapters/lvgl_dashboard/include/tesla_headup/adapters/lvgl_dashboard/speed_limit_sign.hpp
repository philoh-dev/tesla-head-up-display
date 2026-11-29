#pragma once
#include "lvgl.h"

namespace tesla_headup::platform {
// Shared native drawing: white disc and five clipped diagonal black stripes.
void initialize_speed_limit_sign(lv_obj_t& sign);
void set_speed_limit_sign_unrestricted(lv_obj_t& sign, bool unrestricted, int numeric_border_width);
}
