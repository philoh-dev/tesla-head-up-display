#pragma once
#include "lvgl.h"
namespace tesla_headup::platform::assets {
extern const lv_image_dsc_t turn_left_image;
extern const lv_image_dsc_t turn_right_image;
extern const lv_image_dsc_t hud_blind_spot_left_image;
extern const lv_image_dsc_t hud_blind_spot_right_image;
extern lv_image_dsc_t road_scene_vehicle_image;
extern lv_image_dsc_t road_scene_park_image;
extern lv_image_dsc_t autopilot_road_scene_image;
extern lv_image_dsc_t blind_spot_left_image;
extern lv_image_dsc_t blind_spot_right_image;
extern lv_image_dsc_t blind_spot_left_grey_image;
extern lv_image_dsc_t blind_spot_right_grey_image;
[[nodiscard]] bool retain_road_scene_images() noexcept;
void release_road_scene_images() noexcept;
} // namespace tesla_headup::platform::assets
