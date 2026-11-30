#include "tesla_headup/adapters/lvgl_dashboard/lvgl_layout_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/dashboard_geometry.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_font.hpp"

#include <algorithm>
#include <cstdio>

namespace tesla_headup::platform {
LvglLayoutCanvas::InkBounds LvglLayoutCanvas::ink_bounds(const lv_font_t* font, std::string_view text) {
    InkBounds bounds{font->line_height, 0, 0, 0};
    int pen_x = 0;
    bool has_ink = false;
    for (std::size_t index = 0; index < text.size(); ++index) {
        const auto character = static_cast<unsigned char>(text[index]);
        const auto next = index + 1 < text.size() ? static_cast<unsigned char>(text[index + 1]) : 0;
        lv_font_glyph_dsc_t glyph{};
        if (!lv_font_get_glyph_dsc(font, &glyph, character, next)) continue;
        if (glyph.box_h != 0) {
            const int bottom = font->line_height - font->base_line - glyph.ofs_y;
            bounds.top = std::min(bounds.top, bottom - glyph.box_h);
            bounds.bottom = std::max(bounds.bottom, bottom);
            const int left = pen_x + glyph.ofs_x;
            bounds.left = has_ink ? std::min(bounds.left, left) : left;
            bounds.right = std::max(bounds.right, left + glyph.box_w);
            has_ink = true;
        }
        pen_x += glyph.adv_w;
    }
    return bounds;
}
LvglLayoutCanvas::InkBounds LvglLayoutCanvas::ink_bounds(lv_obj_t* label) {
    return ink_bounds(lv_obj_get_style_text_font(label, LV_PART_MAIN),
                      lv_label_get_text(label));
}

lv_obj_t* LvglLayoutCanvas::box(lv_obj_t* parent, int x, int y, int width, int height,
              std::uint32_t color, int radius) {
    auto* object = lv_obj_create(parent);
    if (!object) return nullptr;
    lv_obj_remove_style_all(object);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(object, radius, 0);
    return object;
}

bool LvglLayoutCanvas::initialize_battery(lv_obj_t* composition, int left_margin) {
    battery_label_ = lv_label_create(composition);
    if (!battery_label_) return false;
    lv_obj_set_x(battery_label_, left_margin + battery_label_offset);
    lv_obj_set_style_text_font(battery_label_, &tesla_headup_inter_medium_18, 0);
    lv_obj_set_style_text_color(battery_label_, lv_color_white(), 0);
    battery_group_ = box(composition, left_margin, footer_row_center_y - battery_icon_height / 2,
                         47, battery_icon_height, 0, 0);
    if (!battery_group_) return false;
    lv_obj_set_style_bg_opa(battery_group_, LV_OPA_TRANSP, 0);
    hide_battery();
    auto* body = box(battery_group_, 0, 0, 44, battery_icon_height, 0x7C8589, 2);
    if (!body || !box(body, 2, 2, 40, battery_icon_height - 4, 0x252A2D, 1) ||
        !box(battery_group_, 44, 5, 3, 8, 0x7C8589, 1)) return false;
    battery_fill_ = box(body, 2, 2, 40, battery_icon_height - 4, 0x5CBD68, 1);
    return battery_fill_ != nullptr;
}

void LvglLayoutCanvas::hide_battery() {
    lv_obj_add_flag(battery_group_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(battery_label_, LV_OBJ_FLAG_HIDDEN);
}

void LvglLayoutCanvas::draw_battery(const application::BatteryChargeElement& element) {
    if (!battery_fill_ || element.percent > 100) return;
    battery_drawn_ = true;
    std::array<char, 8> text{};
    std::snprintf(text.data(), text.size(), "%u%%", static_cast<unsigned>(element.percent));
    if (std::string_view{lv_label_get_text(battery_label_)} != text.data()) {
        lv_label_set_text(battery_label_, text.data());
        const auto ink = ink_bounds(battery_label_);
        lv_obj_set_y(battery_label_, footer_row_center_y - (ink.top + ink.bottom) / 2);
    }
    const int width = (40 * element.percent + 50) / 100;
    lv_obj_set_width(battery_fill_, width);
    const auto color = lv_color_hex(element.percent <= 20 ? 0xFFB000 : 0x5CBD68);
    if (!lv_color_eq(lv_obj_get_style_bg_color(battery_fill_, 0), color))
        lv_obj_set_style_bg_color(battery_fill_, color, 0);
    if (width == 0) lv_obj_add_flag(battery_fill_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(battery_fill_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(battery_group_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(battery_label_, LV_OBJ_FLAG_HIDDEN);
}
} // namespace tesla_headup::platform
