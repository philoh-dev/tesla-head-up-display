#pragma once
#include "lvgl.h"
namespace tesla_headup::platform::assets {
extern const lv_image_dsc_t turn_left_image;
extern const lv_image_dsc_t turn_right_image;
extern const lv_image_dsc_t hud_blind_spot_left_image;
extern const lv_image_dsc_t hud_blind_spot_right_image;
extern lv_image_dsc_t perspective_vehicle_image;
extern lv_image_dsc_t perspective_park_image;
extern lv_image_dsc_t autopilot_perspective_image;
extern lv_image_dsc_t blind_spot_left_image;
extern lv_image_dsc_t blind_spot_right_image;
extern lv_image_dsc_t blind_spot_left_grey_image;
extern lv_image_dsc_t blind_spot_right_grey_image;
[[nodiscard]] bool retain_perspective_images() noexcept;
void release_perspective_images() noexcept;
} // namespace tesla_headup::platform::assets
