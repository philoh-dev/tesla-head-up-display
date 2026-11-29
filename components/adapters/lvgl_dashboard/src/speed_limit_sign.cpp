#include "tesla_headup/adapters/lvgl_dashboard/speed_limit_sign.hpp"
#include <cmath>

namespace tesla_headup::platform {
namespace {
void draw_unrestricted(lv_event_t* event) {
    auto* sign = static_cast<lv_obj_t*>(lv_event_get_current_target(event));
    if (!lv_obj_has_state(sign, LV_STATE_USER_1)) return;
    lv_area_t area;
    lv_obj_get_coords(sign, &area);
    const float diameter = lv_area_get_width(&area);
    const float cx = (area.x1 + area.x2) * 0.5F;
    const float cy = (area.y1 + area.y2) * 0.5F;
    const float radius = diameter * 0.5F - 5;
    constexpr float diagonal = 0.70710678F;
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(0x202020);
    line.width = 2;
    for (int stripe = -2; stripe <= 2; ++stripe) {
        const float offset = stripe * 5.0F;
        const float length = std::sqrt(radius * radius - offset * offset);
        // Join the inset ring while keeping the white outer rim clear.
        const float reach = length;
        line.p1 = {static_cast<lv_value_precise_t>(std::lround(cx + (offset - reach) * diagonal)),
                   static_cast<lv_value_precise_t>(std::lround(cy + (offset + reach) * diagonal))};
        line.p2 = {static_cast<lv_value_precise_t>(std::lround(cx + (offset + reach) * diagonal)),
                   static_cast<lv_value_precise_t>(std::lround(cy + (offset - reach) * diagonal))};
        lv_draw_line(lv_event_get_layer(event), &line);
    }
    lv_draw_rect_dsc_t ring;
    lv_draw_rect_dsc_init(&ring);
    ring.bg_opa = LV_OPA_TRANSP;
    ring.radius = LV_RADIUS_CIRCLE;
    ring.border_color = line.color;
    ring.border_width = 2;
    ring.border_opa = LV_OPA_COVER;
    const lv_area_t inner{area.x1 + 4, area.y1 + 4, area.x2 - 4, area.y2 - 4};
    lv_draw_rect(lv_event_get_layer(event), &ring, &inner);
}
}
void initialize_speed_limit_sign(lv_obj_t& sign) {
    lv_obj_add_event_cb(&sign, draw_unrestricted, LV_EVENT_DRAW_POST, nullptr);
}
void set_speed_limit_sign_unrestricted(lv_obj_t& sign, bool unrestricted, int numeric_border_width) {
    const bool changed = lv_obj_has_state(&sign, LV_STATE_USER_1) != unrestricted;
    if (changed) {
        if (unrestricted) lv_obj_add_state(&sign, LV_STATE_USER_1);
        else lv_obj_remove_state(&sign, LV_STATE_USER_1);
        lv_obj_invalidate(&sign);
    }
    const int width = unrestricted ? 1 : numeric_border_width;
    const auto color = lv_color_hex(unrestricted ? 0x202020 : 0xE02020);
    if (lv_obj_get_style_border_width(&sign, 0) != width)
        lv_obj_set_style_border_width(&sign, width, 0);
    if ((changed || unrestricted) && !lv_color_eq(lv_obj_get_style_border_color(&sign, 0), color))
        lv_obj_set_style_border_color(&sign, color, 0);
}
}
