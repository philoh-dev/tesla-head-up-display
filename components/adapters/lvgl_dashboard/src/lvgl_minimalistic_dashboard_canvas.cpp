#include "tesla_headup/adapters/lvgl_dashboard/lvgl_layout_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/dashboard_geometry.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/indicator_images.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_font.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_limit_sign.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>

namespace tesla_headup::platform {
namespace {
// Reserve the orbit's two pixels as well as the requested clear border.
constexpr int inset = 35 + LvglPixelOrbit::maximum_offset;
constexpr int limit_diameter = 72;
constexpr int battery_icon_height = 18;
constexpr int power_bar_height = 6;
constexpr auto foreground = 0xFFFFFFU;
constexpr auto secondary = 0xB8C1C5U;

void hide(lv_obj_t* object) {
    if (object != nullptr) lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}
void show(lv_obj_t* object) {
    lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
}
std::size_t slot(application::TextRole role) {
    switch (role) {
    case application::TextRole::PrimaryValue: return 0;
    case application::TextRole::Unit: return 1;
    case application::TextRole::Gear: return 3;
    case application::TextRole::SpeedLimit: return 4;
    default: return 2;
    }
}
struct InkBounds { int top; int bottom; int left; int right; };
InkBounds ink_bounds(const lv_font_t* font, std::string_view text) {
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
InkBounds ink_bounds(lv_obj_t* label) {
    return ink_bounds(lv_obj_get_style_text_font(label, LV_PART_MAIN),
                      lv_label_get_text(label));
}
void footer(lv_obj_t* label, lv_obj_t* root, bool right, int left_offset = 0) {
    lv_obj_update_layout(label);
    const auto ink = ink_bounds(label);
    constexpr int center_y = footer_row_center_y;
    lv_obj_set_pos(label, right ? lv_obj_get_width(root) - inset - lv_obj_get_width(label) : inset + left_offset,
                   center_y - (ink.top + ink.bottom) / 2);
}
lv_obj_t* box(lv_obj_t* parent, int x, int y, int width, int height,
              std::uint32_t color, int radius) {
    auto* object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(object, radius, 0);
    return object;
}
} // namespace

LvglMinimalisticCanvas::~LvglMinimalisticCanvas() { shutdown(); }
void LvglMinimalisticCanvas::shutdown() noexcept {
    pixel_orbit_.shutdown();
    if (vehicle_assets_retained_) assets::release_perspective_images();
    vehicle_assets_retained_ = false;
    road_vehicle_ = nullptr;
    root_ = nullptr;
    speed_limit_sign_ = nullptr;
    battery_label_ = nullptr;
    battery_group_ = nullptr;
    battery_fill_ = nullptr;
    power_track_ = nullptr;
    power_fill_ = nullptr;
    power_permille_ = 0;
    text_slots_.fill(nullptr);
    image_slots_.fill(nullptr);
    blind_spot_vehicle_slots_.fill(nullptr);
}
bool LvglMinimalisticCanvas::initialize(lv_display_t& display) noexcept {
    if (ready()) return true;
    shutdown();
    if (!assets::retain_perspective_images()) return false;
    vehicle_assets_retained_ = true;
    root_ = pixel_orbit_.initialize(display);
    if (root_ == nullptr) return false;
    speed_limit_sign_ = lv_obj_create(root_);
    lv_obj_remove_style_all(speed_limit_sign_);
    lv_obj_remove_flag(speed_limit_sign_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(speed_limit_sign_, limit_diameter, limit_diameter);
    lv_obj_set_style_radius(speed_limit_sign_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(speed_limit_sign_, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(speed_limit_sign_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(speed_limit_sign_, lv_color_hex(0xE02020), 0);
    lv_obj_set_style_border_width(speed_limit_sign_, 8, 0);
    initialize_speed_limit_sign(*speed_limit_sign_);
    for (auto*& label : text_slots_) {
        label = lv_label_create(root_);
        hide(label);
        lv_obj_set_style_text_color(label, lv_color_hex(foreground), 0);
    }
    hide(speed_limit_sign_);
    battery_label_ = lv_label_create(root_);
    hide(battery_label_);
    lv_obj_set_style_text_font(battery_label_, &tesla_headup_inter_medium_18, 0);
    lv_obj_set_style_text_color(battery_label_, lv_color_hex(foreground), 0);
    // Retain the perspective outline and colors with a taller 18 px body.
    battery_group_ = box(root_, 0, 0, 47, battery_icon_height, 0, 0);
    lv_obj_set_style_bg_opa(battery_group_, LV_OPA_TRANSP, 0);
    hide(battery_group_);
    auto* body = box(battery_group_, 0, 0, 44, battery_icon_height, 0x7C8589, 2);
    box(body, 2, 2, 40, battery_icon_height - 4, 0x252A2D, 1);
    box(battery_group_, 44, 5, 3, 8, 0x7C8589, 1);
    battery_fill_ = box(body, 2, 2, 40, battery_icon_height - 4, 0x5CBD68, 1);
    power_track_ = box(root_, 0, 0, 1, power_bar_height, 0x2B3236, 3);
    power_fill_ = box(power_track_, 0, 0, 1, power_bar_height, secondary, 0);
    hide(power_fill_);
    // All images are small project-created indicators, prepared at native size.
    for (std::size_t i = 0; i < 2; ++i) {
        image_slots_[i] = lv_image_create(root_);
        hide(image_slots_[i]);
    }
    for (std::size_t side = 0; side < 2; ++side) {
        auto*& icon = blind_spot_vehicle_slots_[side];
        icon = lv_image_create(root_);
        hide(icon);
        lv_image_set_src(icon, side == 0 ? &assets::hud_blind_spot_left_image :
                                          &assets::hud_blind_spot_right_image);
        const int gap_top = inset + assets::turn_left_image.header.h;
        constexpr int gap_bottom = footer_row_center_y - battery_icon_height / 2;
        const int icon_y = (gap_top + gap_bottom - assets::hud_blind_spot_left_image.header.h) / 2;
        lv_obj_align(icon, side == 0 ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT,
                     side == 0 ? inset : -inset, icon_y);
    }
    road_vehicle_ = lv_image_create(root_);
    if (road_vehicle_ == nullptr) return false;
    lv_image_set_src(road_vehicle_, &assets::perspective_park_image);
    lv_image_set_scale(road_vehicle_, 192);
    // Match Perspective's parked-car center (300,195) and 75% asset scale.
    lv_obj_align(road_vehicle_, LV_ALIGN_TOP_MID, 0,
        195 - assets::perspective_park_image.header.h / 2);
    hide(road_vehicle_);
    begin_frame();
    // Resolve the surface before selecting fonts in the first telemetry frame.
    lv_obj_update_layout(root_);
    return true;
}
bool LvglMinimalisticCanvas::ready() const noexcept { return root_ != nullptr; }
void LvglMinimalisticCanvas::begin_frame() {
    text_drawn_.fill(false);
    vehicle_drawn_.fill(false);
    turn_signal_active_.fill(false);
    battery_drawn_ = autopilot_active_ = false;
    power_permille_ = 0;
}

void LvglMinimalisticCanvas::draw_text(const application::TextElement& element) {
    if (!ready()) return;
    const auto index = slot(element.role);
    text_drawn_[index] = true;
    auto* label = text_slots_[index];
    std::array<char, 32> text{};
    std::copy_n(element.text.begin(), std::min(element.text.size(), text.size() - 1), text.begin());
    if (std::string_view{lv_label_get_text(label)} != text.data())
        lv_label_set_text(label, text.data());
    const lv_font_t* font = &tesla_headup_inter_medium_18;
    auto color = foreground;
    switch (element.role) {
    case application::TextRole::PrimaryValue:
        font = &tesla_headup_inter_regular_160;
        break;
    case application::TextRole::Unit: color = secondary; break;
    case application::TextRole::Gear: break;
    case application::TextRole::SpeedLimit:
        set_speed_limit_sign_unrestricted(*speed_limit_sign_, element.unrestricted_speed_limit, 8);
        font = &tesla_headup_inter_semibold_26;
        color = 0x000000;
        show(speed_limit_sign_);
        break;
    case application::TextRole::StatusInfo: color = secondary; break;
    case application::TextRole::StatusWarning: color = 0xFFB000; break;
    case application::TextRole::StatusCritical: color = 0xFF453A; break;
    }
    if (lv_obj_get_style_text_font(label, 0) != font)
        lv_obj_set_style_text_font(label, font, 0);
    if (!lv_color_eq(lv_obj_get_style_text_color(label, 0), lv_color_hex(color)))
        lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    show(label);
}
void LvglMinimalisticCanvas::draw_symbol(const application::SymbolElement& element) {
    if (!ready() || !element.visible) return;
    if (element.symbol == application::Symbol::Autopilot &&
        element.role == application::SymbolRole::Autopilot) {
        autopilot_active_ = element.illuminated;
        return;
    }
    const bool left = element.symbol == application::Symbol::LeftArrow;
    if (!left && element.symbol != application::Symbol::RightArrow) return;
    turn_signal_active_[left ? 0 : 1] = true;
    auto* image = image_slots_[left ? 0 : 1];
    const auto* source = left ? &assets::turn_left_image : &assets::turn_right_image;
    if (lv_image_get_src(image) != source) lv_image_set_src(image, source);
    const auto opacity = static_cast<lv_opa_t>(element.illuminated ? LV_OPA_COVER : LV_OPA_50);
    if (lv_obj_get_style_image_opa(image, 0) != opacity)
        lv_obj_set_style_image_opa(image, opacity, 0);
    const auto alignment = left ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT;
    if (lv_obj_get_style_align(image, 0) != alignment) lv_obj_set_align(image, alignment);
    lv_obj_set_pos(image,
                 left ? inset : -inset, inset);
    show(image);
}
void LvglMinimalisticCanvas::draw_battery(const application::BatteryChargeElement& element) {
    if (!ready() || element.percent > 100) return;
    battery_drawn_ = true;
    std::array<char, 8> text{};
    std::snprintf(text.data(), text.size(), "%u%%", static_cast<unsigned>(element.percent));
    if (std::string_view{lv_label_get_text(battery_label_)} != text.data())
        lv_label_set_text(battery_label_, text.data());
    const int width = (40 * element.percent + 50) / 100;
    lv_obj_set_width(battery_fill_, width);
    const auto color = lv_color_hex(element.percent <= 20 ? 0xFFB000 : 0x5CBD68);
    if (!lv_color_eq(lv_obj_get_style_bg_color(battery_fill_, 0), color))
        lv_obj_set_style_bg_color(battery_fill_, color, 0);
    if (width == 0) hide(battery_fill_);
    else show(battery_fill_);
    show(battery_group_);
    show(battery_label_);
}
void LvglMinimalisticCanvas::draw_power(const application::PowerBarElement& element) {
    if (!ready()) return;
    power_permille_ = static_cast<std::int16_t>(
        std::clamp<std::int32_t>(element.permille, -1000, 1000));
}
void LvglMinimalisticCanvas::draw_edge_gradient(const application::EdgeGradientElement& element) {
    if (!ready()) return;
    const auto side = element.edge == application::DisplayEdge::Left ? 0 : 1;
    vehicle_drawn_[side] = true;
    show(blind_spot_vehicle_slots_[side]);
}
void LvglMinimalisticCanvas::end_frame() {
    if (!ready()) return;
    for (std::size_t index = 0; index < text_slots_.size(); ++index)
        if (!text_drawn_[index]) hide(text_slots_[index]);
    if (!text_drawn_[slot(application::TextRole::SpeedLimit)]) hide(speed_limit_sign_);
    const auto* gear = text_slots_[slot(application::TextRole::Gear)];
    const bool parked = !lv_obj_has_flag(gear, LV_OBJ_FLAG_HIDDEN) &&
                        std::string_view{lv_label_get_text(gear)} == "P";
    if (parked) {
        hide(text_slots_[slot(application::TextRole::PrimaryValue)]);
        hide(text_slots_[slot(application::TextRole::Unit)]);
        hide(text_slots_[slot(application::TextRole::SpeedLimit)]);
        hide(speed_limit_sign_);
        show(road_vehicle_);
    } else {
        hide(road_vehicle_);
    }
    if (!battery_drawn_) { hide(battery_label_); hide(battery_group_); }
    const auto border = lv_color_hex(lv_obj_has_state(speed_limit_sign_, LV_STATE_USER_1)
        ? 0x202020 : autopilot_active_ ? 0x0071FF : 0xE02020);
    if (!lv_color_eq(lv_obj_get_style_border_color(speed_limit_sign_, 0), border))
        lv_obj_set_style_border_color(speed_limit_sign_, border, 0);
    for (std::size_t side = 0; side < 2; ++side) {
        if (!turn_signal_active_[side]) hide(image_slots_[side]);
        if (!vehicle_drawn_[side]) hide(blind_spot_vehicle_slots_[side]);
    }
    // Resolve after all features so draw order and the blink's dark phase do
    // not affect the occupied-side warning color.
    for (std::size_t side = 0; side < 2; ++side) {
        auto* icon = blind_spot_vehicle_slots_[side];
        if (!lv_color_eq(lv_obj_get_style_image_recolor(icon, 0), lv_color_hex(0xFF453A)))
            lv_obj_set_style_image_recolor(icon, lv_color_hex(0xFF453A), 0);
        const auto opacity = static_cast<lv_opa_t>(turn_signal_active_[side] ? LV_OPA_COVER : LV_OPA_TRANSP);
        if (lv_obj_get_style_image_recolor_opa(icon, 0) != opacity)
            lv_obj_set_style_image_recolor_opa(icon, opacity, 0);
    }
    lv_obj_update_layout(root_);
    auto* speed = text_slots_[0];
    auto* unit = text_slots_[1];
    // A fixed digit envelope keeps the baseline stable as the value changes.
    const auto speed_ink = ink_bounds(lv_obj_get_style_text_font(speed, LV_PART_MAIN),
                                      "0123456789");
    // Top-align the group with the safe panel inset, including orbit clearance.
    constexpr int speed_top = inset;
    const int speed_y = speed_top - speed_ink.top;
    const bool has_speed = !lv_obj_has_flag(speed, LV_OBJ_FLAG_HIDDEN);
    const bool has_unit = !lv_obj_has_flag(unit, LV_OBJ_FLAG_HIDDEN);
    const int speed_width = has_speed ? lv_obj_get_width(speed) : 0;
    const int gap = has_speed && has_unit ? 4 : 0;
    const int group_width = speed_width + gap + (has_unit ? lv_obj_get_width(unit) : 0);
    const int group_x = (lv_obj_get_width(root_) - group_width) / 2;
    lv_obj_set_pos(speed, group_x, speed_y);
    // Center both labels together and align their visible glyph bottoms.
    const int unit_x = group_x + speed_width + gap;
    const auto unit_ink = ink_bounds(unit);
    const int unit_y = speed_y + speed_ink.bottom - unit_ink.bottom;
    lv_obj_set_pos(unit, unit_x, unit_y);
    // Follow the unit's visible center as the centered speed group changes width.
    // During startup without a unit, keep the sign within the right inset.
    const int sign_x = has_unit
        ? unit_x + (unit_ink.left + unit_ink.right - limit_diameter) / 2
        : lv_obj_get_width(root_) - inset - limit_diameter;
    // Anchor to the fixed digit envelope, not the current glyphs: individual
    // digits have different painted tops and must not move the sign.
    constexpr int sign_y = speed_top;
    if (lv_obj_get_style_align(speed_limit_sign_, 0) != LV_ALIGN_TOP_LEFT)
        lv_obj_set_align(speed_limit_sign_, LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(speed_limit_sign_, sign_x, sign_y);
    const auto limit_ink = ink_bounds(text_slots_[4]);
    // Center painted glyphs, excluding asymmetric side bearings and font padding.
    if (lv_obj_get_style_align(text_slots_[4], 0) != LV_ALIGN_TOP_LEFT)
        lv_obj_set_align(text_slots_[4], LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(text_slots_[4],
        sign_x + (limit_diameter - limit_ink.left - limit_ink.right) / 2,
        sign_y + (limit_diameter - limit_ink.top - limit_ink.bottom) / 2);
    footer(battery_label_, root_, false, 58);
    lv_obj_set_pos(battery_group_, inset,
        footer_row_center_y - battery_icon_height / 2);
    footer(text_slots_[2], root_, true);
    footer(text_slots_[3], root_, true);
    // A connection warning takes precedence regardless of feature draw order.
    if (!lv_obj_has_flag(text_slots_[2], LV_OBJ_FLAG_HIDDEN)) hide(text_slots_[3]);
    lv_obj_update_layout(root_);
    // Reserve enough room for 100% so charge changes cannot shift the gauge.
    // A longer connection message shortens it rather than covering it.
    const int bar_left = inset + 58 + 50 + 16;
    auto* right_label = !lv_obj_has_flag(text_slots_[2], LV_OBJ_FLAG_HIDDEN)
                            ? text_slots_[2] : text_slots_[3];
    const int bar_right = (lv_obj_has_flag(right_label, LV_OBJ_FLAG_HIDDEN)
                              ? lv_obj_get_width(root_) - inset
                              : lv_obj_get_x(right_label)) - 16;
    const int half = std::max(0, (bar_right - bar_left) / 2);
    constexpr int bar_y = footer_row_center_y - power_bar_height / 2;
    lv_obj_set_pos(power_track_, bar_left, bar_y);
    lv_obj_set_width(power_track_, half * 2);
    if (parked || half < 8) hide(power_track_);
    else show(power_track_);
    const int fill = (half * std::abs(static_cast<int>(power_permille_)) + 500) / 1000;
    if (fill == 0 || half < 8) hide(power_fill_);
    else {
        lv_obj_set_pos(power_fill_, power_permille_ > 0 ? half - fill : half, 0);
        lv_obj_set_width(power_fill_, fill);
        const auto color = lv_color_hex(power_permille_ > 0 ? secondary : 0x5CBD68);
        if (!lv_color_eq(lv_obj_get_style_bg_color(power_fill_, 0), color))
            lv_obj_set_style_bg_color(power_fill_, color, 0);
        show(power_fill_);
    }
    lv_obj_update_layout(root_);
}
} // namespace tesla_headup::platform
