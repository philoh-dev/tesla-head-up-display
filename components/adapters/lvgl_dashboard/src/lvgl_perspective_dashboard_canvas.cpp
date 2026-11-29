#include "tesla_headup/adapters/lvgl_dashboard/lvgl_layout_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/dashboard_geometry.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/indicator_images.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_font.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_limit_sign.hpp"
#include "src/draw/lv_draw_private.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <string_view>
#include <span>
#include <utility>
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif

namespace tesla_headup::platform {
namespace {

constexpr auto background = 0x000000U;
constexpr auto foreground = 0xF4F7F8U;
constexpr auto secondary_foreground = 0xB8C1C5U;
constexpr auto lane_foreground = 0xD9E0E3U;
// Dominant blue in the RGB565A8 Autopilot asset (RGB565 0x039F).
constexpr auto autopilot_blue = 0x0071FFU;
constexpr auto status_warning = 0xFFB000U;
constexpr auto status_critical = 0xFF453AU;
constexpr auto blind_spot_red = 0xE02020U;
constexpr auto speed_limit_red = 0xE02020U;
constexpr auto speed_limit_white = 0xFFFFFFU;
constexpr auto speed_limit_black = 0x000000U;



std::size_t text_slot(application::TextRole role) noexcept {
    switch (role) {
    case application::TextRole::PrimaryValue:
        return 0;
    case application::TextRole::Unit:
        return 1;
    case application::TextRole::StatusInfo:
    case application::TextRole::StatusWarning:
    case application::TextRole::StatusCritical:
        return 2;
    case application::TextRole::Gear:
        return 3;
    case application::TextRole::SpeedLimit:
        return 4;
    }
    return 0;
}
constexpr auto speed_rail_marker = 0x2B3236U;
constexpr std::int32_t driving_height = 408; // Rive reference height, before panel mapping and clearance.
constexpr std::int32_t status_height = 72;


// Match the 50 Hz refresh budget; do not rebuild geometry faster than output.
// Motion remains distance/time based, including when frames run late.
constexpr std::uint32_t animation_period_ms = 20;
// Rive MYJ SG: road_projection_cache.py reference coordinates (800x480).
// Map this artwork space to native 600x450 widgets; no alternate panel target.
// Four long visible markings, plus the sample entering at the horizon, as in
// the user's live Rive reference. Keep the same distance-based motion clock.
constexpr std::size_t juniper_rows = 5;
constexpr int juniper_top = 86;
constexpr int juniper_bottom = 398;
constexpr std::uint32_t juniper_cycle_units = 37'314; // 10.365 metres * 3600.
constexpr int scale_px(int value) {
    return value < 0 ? -((-value * 3 + 2) / 4) : (value * 3 + 2) / 4;
}

constexpr int scenery_height_px = scale_px(driving_height) - additional_bottom_margin;
constexpr float scenery_y_scale = static_cast<float>(scenery_height_px) / driving_height;
constexpr int road_y(int value) {
    const int magnitude = value < 0 ? -value : value;
    const int scaled = (magnitude * scenery_height_px + driving_height / 2) / driving_height;
    return value < 0 ? -scaled : scaled;
}


struct LineSpec {
    std::array<lv_point_precise_t, 2> points;
    std::int32_t width;
    std::uint32_t color;
};

// Every boundary is a ray from the same VP to its own bottom anchor.
constexpr int project_lane_x(bool outer, bool right, int y) {
    const int half_width = static_cast<int>(43.2F + (y - 86.4F) * 39.6F / 312.0F + 0.5F);
    return 400 + (right ? 1 : -1) * (outer ? 3 : 1) * half_width;
}

// One depth treatment for blue and gray markings, also during animation.
void style_road_line(lv_obj_t* line) {
    lv_obj_set_style_line_width(line, 8, LV_PART_MAIN);
    lv_obj_set_style_line_opa(line, LV_OPA_COVER, LV_PART_MAIN);
}

// Rasterize a stationary full ray, revealing only the moving dash window.
// Moving rounded endpoints made LVGL choose a slightly different raster slope
// every time either endpoint crossed a pixel, especially on the outer lanes.
struct RoadRay { bool outer; };
std::array<RoadRay, 2> road_rays{{{false}, {true}}};

int sample_rive_road_alpha(float source_y) {
    // Match Rive's sampled smoothstep gradient stops, rather than applying
    // one opacity to the whole dash. Top fade: 25%; bottom fade: 12%.
    const float fraction = (source_y - 86.4F) / 312.0F;
    const float fade = std::clamp(std::min(fraction / 0.25F,
                                         (1 - fraction) / 0.12F), 0.0F, 1.0F);
    constexpr std::array<int, 5> stops{0, 40, 128, 215, 255};
    const float sample = fade * 4;
    const int index = std::min(3, static_cast<int>(sample));
    return static_cast<int>(std::lround(stops[index] +
        (stops[index + 1] - stops[index]) * (sample - index)));
}

int rive_road_alpha(int panel_y) {
    // This depth fade is stationary. Sample it once instead of repeating the
    // float interpolation for every dash, scanline and partial-buffer flush.
    static const auto values = [] {
        std::array<std::uint8_t, scenery_height_px + 1> result{};
        for (std::size_t y = 0; y < result.size(); ++y)
            result[y] = static_cast<std::uint8_t>(sample_rive_road_alpha(y / scenery_y_scale));
        return result;
    }();
    return panel_y < 0 || panel_y >= static_cast<int>(values.size()) ? 0 : values[panel_y];
}

void draw_rive_road_marking(lv_layer_t* layer, const lv_area_t& clip,
                            const lv_area_t& bounds, const lv_draw_line_dsc_t& original,
                            const RoadRay& ray, lv_opa_t opacity) {
    constexpr float scale = 0.75F;
    auto top = original.p1;
    auto bottom = original.p2;
    if (!ray.outer) {
        // Dash endpoints only define the reveal window. Rasterize the same
        // full-length tapered ray at every phase, avoiding moving slope and
        // midpoint-width rounding that made the lane visibly breathe.
        const bool right = original.p1.x + original.p2.x > bounds.x1 + bounds.x2;
        top = {static_cast<lv_value_precise_t>(bounds.x1 + scale_px(project_lane_x(false, right, juniper_top))),
               static_cast<lv_value_precise_t>(bounds.y1 + road_y(juniper_top))};
        bottom = {static_cast<lv_value_precise_t>(bounds.x1 + scale_px(project_lane_x(false, right, juniper_bottom))),
                  static_cast<lv_value_precise_t>(bounds.y1 + road_y(juniper_bottom))};
    }
    lv_draw_triangle_dsc_t boundary;
    lv_draw_triangle_dsc_init(&boundary);
    // Rive widths are 4..16 for the inner lane and 4..12 for the outer.
    // One triangle gives a continuous stationary taper without width steps.
    const float bottom_width = ray.outer ? 12.0F : 16.0F;
    const float apex_extension = 4.0F / (bottom_width - 4.0F);
    const float dx = bottom.x - top.x;
    const float dy = bottom.y - top.y;
    const float half_width = (bottom_width / 2.25F) * scale *
        std::hypot(1.0F, dx / dy) * 0.5F;
    boundary.p[0] = {static_cast<lv_value_precise_t>(std::lround(top.x - dx * apex_extension)),
                     static_cast<lv_value_precise_t>(std::lround(top.y - dy * apex_extension))};
    boundary.p[1] = {static_cast<lv_value_precise_t>(std::lround(bottom.x - half_width)), bottom.y};
    boundary.p[2] = {static_cast<lv_value_precise_t>(std::lround(bottom.x + half_width)), bottom.y};
    boundary.color = original.color;
    constexpr int padding = 5;
    const int first = std::max<int>(clip.y1, static_cast<int>(original.p1.y) - padding);
    const int last = std::min<int>(clip.y2, static_cast<int>(original.p2.y) + padding);
    const auto saved_clip = layer->_clip_area;
    const float start = (original.p1.y - bounds.y1) / scenery_y_scale;
    const float end = (original.p2.y - bounds.y1) / scenery_y_scale;
    const float inverse_length = 1.0F / std::max(1.0F, end - start);
    const auto paint_at = [&](int row) {
        const float source_y = (row - bounds.y1) / scenery_y_scale;
        int alpha = opacity * rive_road_alpha(row - bounds.y1) / 255;
        if (!ray.outer) {
            // The supplied live-dashboard image feathers both ends of every
            // dash, in addition to the road-wide distance fade.
            const float along = (source_y - start) * inverse_length;
            const float feather = std::clamp(std::min(along, 1 - along) / 0.2F, 0.0F, 1.0F);
            alpha = static_cast<int>(alpha * feather * feather * (3 - 2 * feather));
        }
        return alpha;
    };
    // Evaluate the fade per pixel row to avoid visible bands. Equal adjacent
    // rows share one draw task, including the long opaque part of each dash.
    for (int y = first; y <= last;) {
        const auto paint = paint_at(y);
        int end = y;
        while (end < last && paint_at(end + 1) == paint) ++end;
        layer->_clip_area = clip;
        layer->_clip_area.y1 = y;
        layer->_clip_area.y2 = end;
        boundary.opa = static_cast<lv_opa_t>(paint);
        if (boundary.opa != 0) {
            lv_draw_triangle(layer, &boundary);
        }
        y = end + 1;
    }
    layer->_clip_area = saved_clip;
}

void draw_stationary_road_ray(lv_event_t* event) {
    auto* task = static_cast<lv_draw_task_t*>(lv_event_get_param(event));
    auto* original = lv_draw_task_get_line_dsc(task);
    if (original == nullptr) return;
    const auto& ray = *static_cast<const RoadRay*>(lv_event_get_user_data(event));
    auto* object = static_cast<lv_obj_t*>(lv_event_get_current_target(event));
    lv_area_t bounds;
    lv_obj_get_coords(lv_obj_get_parent(object), &bounds);
    const auto opacity = original->opa;
    original->opa = LV_OPA_TRANSP;
    if (original->p2.y <= original->p1.y) return;
    draw_rive_road_marking(original->base.layer, task->clip_area, bounds, *original, ray, opacity);
}

void attach_stationary_ray(lv_obj_t* line, bool outer) {
    lv_obj_add_flag(line, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(line, draw_stationary_road_ray, LV_EVENT_DRAW_TASK_ADDED,
        &road_rays[outer ? 1 : 0]);
}

// Shared perspective samples reproduce the Rive road's dash spacing and speed.
int juniper_dash_y(int row, int endpoint, float phase) {
    const float position = std::clamp(row - 1 + endpoint * 0.72F + phase, 0.0F, 3.72F);
    return static_cast<int>(std::lround(86.4F +
        312.0F * std::pow(position / 3.72F, 1.25F)));
}
const auto road_lines = [] {
    std::array<LineSpec, juniper_rows * 2> result{};
    for (int side = 0; side < 2; ++side)
        for (int row = 0; row < static_cast<int>(juniper_rows); ++row) {
            const int top = juniper_dash_y(row, 0, 0), bottom = juniper_dash_y(row, 1, 0);
            result[side * juniper_rows + row] = {{{
                {static_cast<lv_value_precise_t>(project_lane_x(false, side != 0, top)), static_cast<lv_value_precise_t>(top)},
                {static_cast<lv_value_precise_t>(project_lane_x(false, side != 0, bottom)), static_cast<lv_value_precise_t>(bottom)}}},
                4, lane_foreground};
        }
    return result;
}();

const lv_image_dsc_t& vehicle_image(int side, bool red, bool parked = false) {
    if (side < 0) return parked ? assets::perspective_park_image : assets::perspective_vehicle_image;
    return side == 0 ? (red ? assets::blind_spot_left_image : assets::blind_spot_left_grey_image)
                     : (red ? assets::blind_spot_right_image : assets::blind_spot_right_grey_image);
}

const lv_font_t* value_font(bool limit) {
    return limit ? &tesla_headup_inter_semibold_26 : &tesla_headup_inter_regular_83;
}
const lv_font_t* footer_font() { return &tesla_headup_inter_medium_18; }
// Use painted glyph bounds rather than the font's invisible line padding.
std::array<int, 2> text_ink_bounds(const lv_font_t* font, std::string_view text) {
    int top = font->line_height, bottom = 0;
    for (const unsigned char character : text) {
        lv_font_glyph_dsc_t glyph{};
        if (!lv_font_get_glyph_dsc(font, &glyph, character, 0) || glyph.box_h == 0) continue;
        const int end = font->line_height - font->base_line - glyph.ofs_y;
        top = std::min(top, end - glyph.box_h);
        bottom = std::max(bottom, end);
    }
    return {top, bottom};
}

std::uint16_t parse_speed(std::string_view text) noexcept {
    std::uint16_t result = 0;
    for (const char character : text) {
        if (character < '0' || character > '9') {
            break;
        }
        result = static_cast<std::uint16_t>(
            result * 10U + static_cast<unsigned>(character - '0'));
    }
    return result;
}

std::uint16_t miles_per_hour_to_kilometres_per_hour(
    std::uint16_t miles_per_hour) noexcept {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint32_t>(miles_per_hour) * 1'609'344U +
         500'000U) /
        1'000'000U);
}

void prepare_object(lv_obj_t& object) {
    lv_obj_remove_flag(&object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(&object, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(&object, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(&object, 0, LV_PART_MAIN);
}

void hide(lv_obj_t* object) {
    if (object != nullptr) {
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    }
}

void show(lv_obj_t& object) {
    lv_obj_remove_flag(&object, LV_OBJ_FLAG_HIDDEN);
}

void set_image_source(lv_obj_t* image, const lv_image_dsc_t* source) {
    if (lv_image_get_src(image) != source) lv_image_set_src(image, source);
}

void align_object(lv_obj_t* object, lv_align_t alignment, int x, int y) {
    // lv_obj_align rewrites the style even when alignment is unchanged.
    if (lv_obj_get_style_align(object, LV_PART_MAIN) != alignment)
        lv_obj_set_align(object, alignment);
    lv_obj_set_pos(object, x, y);
}

lv_obj_t* create_box(
    lv_obj_t& parent,
    std::int32_t x,
    std::int32_t y,
    std::int32_t width,
    std::int32_t height,
    std::uint32_t color,
    std::int32_t radius = 0) {
    lv_obj_t* box = lv_obj_create(&parent);
    if (box == nullptr) {
        return nullptr;
    }
    prepare_object(*box);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, width, height);
    lv_obj_set_style_bg_color(box, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(box, radius, LV_PART_MAIN);
    return box;
}

lv_obj_t* create_region(lv_obj_t& parent, int y, int height, int width) {
    auto* region = lv_obj_create(&parent);
    if (region == nullptr) return nullptr;
    lv_obj_remove_style_all(region);
    prepare_object(*region);
    lv_obj_remove_flag(region, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(region, 0, y);
    lv_obj_set_size(region, width, height);
    lv_obj_set_style_bg_opa(region, LV_OPA_TRANSP, LV_PART_MAIN);
    return region;
}

// The outer boundaries remain neutral even when Autopilot colors the ego lane.
// Adjacent lanes have the same projected width as the ego lane at every depth.
void outer_geometry(const std::array<lv_point_precise_t, 2>& inner,
                    std::array<lv_point_precise_t, 2>& outer, bool right) {
    for (std::size_t i = 0; i < outer.size(); ++i) {
        outer[i] = inner[i];
        outer[i].x = project_lane_x(true, right, outer[i].y);
    }
}

void set_native_segment(lv_obj_t* line, std::array<lv_point_precise_t, 2>& points) {
    // A line with absolute points at object origin (0,0) invalidates the whole
    // rectangle back to that origin. Bound each dash to its actual segment.
    const auto x = std::min(points[0].x, points[1].x);
    const auto y = std::min(points[0].y, points[1].y);
    for (auto& point : points) { point.x -= x; point.y -= y; }
    lv_obj_set_pos(line, static_cast<int>(x), static_cast<int>(y));
    lv_line_set_points(line, points.data(), points.size());
}

bool create_perspective(
    lv_obj_t& root,
    std::array<lv_obj_t*, 10>& line_slots,
    std::array<std::array<lv_point_precise_t, 2>, 10>& line_points,
    std::array<lv_obj_t*, 10>& outer_slots,
    std::array<std::array<lv_point_precise_t, 2>, 10>& outer_points) {
    for (std::size_t index = 0; index < road_lines.size(); ++index) {
        auto* line = lv_line_create(&root);
        if (line == nullptr) return false;
        line_slots[index] = line;
        attach_stationary_ray(line, false);
        line_points[index] = road_lines[index].points;
        for (auto& point : line_points[index]) {
            point.x = scale_px(static_cast<int>(point.x));
            point.y = road_y(static_cast<int>(point.y));
        }
        set_native_segment(line, line_points[index]);
        lv_obj_set_style_line_color(line, lv_color_hex(lane_foreground), LV_PART_MAIN);
        style_road_line(line);
        lv_obj_set_style_line_rounded(line, true, LV_PART_MAIN);
        if (index % juniper_rows != 0) continue;
        auto* outer = lv_line_create(&root);
        if (outer == nullptr) return false;
        outer_slots[index] = outer;
        attach_stationary_ray(outer, true);
        outer_points[index] = {{{0, juniper_top}, {0, juniper_bottom}}};
        outer_geometry(outer_points[index], outer_points[index], index >= juniper_rows);
        for (auto& point : outer_points[index]) {
            point.x = scale_px(static_cast<int>(point.x));
            point.y = road_y(static_cast<int>(point.y));
        }
        set_native_segment(outer, outer_points[index]);
        lv_obj_set_style_line_color(outer, lv_color_hex(0x566068), LV_PART_MAIN);
        style_road_line(outer);
        lv_obj_set_style_line_rounded(outer, true, LV_PART_MAIN);
    }
    return true;
}

const lv_image_dsc_t* symbol_image(application::Symbol symbol) {
    switch (symbol) {
    case application::Symbol::LeftArrow: return &assets::turn_left_image;
    case application::Symbol::RightArrow: return &assets::turn_right_image;
    case application::Symbol::Autopilot: return &assets::autopilot_perspective_image;
    }
    return nullptr;
}

}  // namespace

int LvglPerspectiveCanvas::px(int value) const noexcept { return scale_px(value); }

lv_obj_t* LvglPerspectiveCanvas::scaled_box(lv_obj_t& parent, int x, int y, int width,
                                        int height, std::uint32_t color, int radius) {
    return create_box(parent, px(x), px(y), px(width), px(height), color, px(radius));
}

LvglPerspectiveCanvas::~LvglPerspectiveCanvas() {
    shutdown();
}

void LvglPerspectiveCanvas::shutdown() noexcept {
    if (road_animation_timer_ != nullptr) {
        lv_timer_delete(road_animation_timer_);
        road_animation_timer_ = nullptr;
    }
    pixel_orbit_.shutdown();
    if (vehicle_assets_retained_) assets::release_perspective_images();
    vehicle_assets_retained_ = false;
    road_line_slots_.fill(nullptr);
    outer_line_slots_.fill(nullptr);
    road_phase_units_ = 0;
    root_ = nullptr;
    status_bar_ = nullptr;
    status_autopilot_ = nullptr;
    speed_limit_sign_ = nullptr;
    power_fill_ = nullptr;
    power_track_ = nullptr;
    battery_group_ = nullptr;
    battery_fill_ = nullptr;
    battery_label_ = nullptr;
}

void LvglPerspectiveCanvas::road_animation_tick(lv_timer_t* timer) {
    auto* canvas = static_cast<LvglPerspectiveCanvas*>(
        lv_timer_get_user_data(timer));
    if (canvas == nullptr) {
        return;
    }

    const std::uint32_t now = lv_tick_get();
    const std::uint32_t elapsed = now - canvas->last_animation_tick_;
    canvas->last_animation_tick_ = now;
    if (canvas->road_speed_kmh_ == 0 || canvas->road_direction_ == 0 ||
        elapsed == 0) {
        return;
    }

    const std::uint64_t travelled = static_cast<std::uint64_t>(canvas->road_speed_kmh_) * elapsed;
    const auto delta = travelled % juniper_cycle_units;
    canvas->road_phase_units_ = static_cast<std::uint32_t>(
        (canvas->road_phase_units_ + (canvas->road_direction_ > 0 ? delta : juniper_cycle_units - delta))
        % juniper_cycle_units);
    canvas->update_road_geometry();
}

void LvglPerspectiveCanvas::update_road_geometry() noexcept {
    auto* display = lv_obj_get_display(root_);
    const bool batch = lv_display_is_invalidation_enabled(display);
    if (batch) lv_display_enable_invalidation(display, false);
    const float phase = static_cast<float>(road_phase_units_) / juniper_cycle_units;
    for (std::size_t side = 0; side < 2; ++side) {
        for (std::size_t row = 0; row < juniper_rows; ++row) {
            const auto slot = side * juniper_rows + row;
            auto& points = road_line_points_[slot];
            for (int end = 0; end < 2; ++end) {
                const int y = juniper_dash_y(static_cast<int>(row), end, phase);
                points[end] = {static_cast<lv_value_precise_t>(px(project_lane_x(false, side != 0, y))),
                               static_cast<lv_value_precise_t>(road_y(y))};
            }
            set_native_segment(road_line_slots_[slot], points);
        }
    }
    if (batch) {
        lv_display_enable_invalidation(display, true);
        auto* scenery = lv_obj_get_parent(road_line_slots_[0]);
        lv_area_t bounds;
        lv_obj_get_coords(scenery, &bounds);
        // Batch the old/new dash positions into two narrow lane strips.
        // Dozens of separate mutations otherwise overflow LVGL's 32-area
        // invalidation queue and force a full-screen redraw.
        for (const bool right : {false, true}) {
            const auto a = px(project_lane_x(false, right, juniper_top));
            const auto b = px(project_lane_x(false, right, juniper_bottom));
            const lv_area_t strip{bounds.x1 + std::min(a, b) - 6,
                bounds.y1 + road_y(juniper_top) - 6,
                bounds.x1 + std::max(a, b) + 6,
                bounds.y1 + road_y(juniper_bottom) + 6};
            lv_obj_invalidate_area(scenery, &strip);
        }
    }
}

bool LvglPerspectiveCanvas::initialize(lv_display_t& display) noexcept {
    shutdown();
    if (lv_display_get_horizontal_resolution(&display) != 600 ||
        lv_display_get_vertical_resolution(&display) != 450) return false;
    if (!assets::retain_perspective_images()) return false;
    vehicle_assets_retained_ = true;
    root_ = pixel_orbit_.initialize(display);
    if (root_ == nullptr) {
        return false;
    }

    {
        auto* composition = root_;
        const auto main_height = 468;
        const auto footer_height = status_height;
        const auto width = 800;
        // Shorten the driving region and raise the footer by the added margin.
        root_ = create_region(*composition, 0, px(main_height) - additional_bottom_margin, px(width));
        const auto footer_top = 540 - footer_height;
        status_bar_ = create_region(*composition, px(footer_top) - additional_bottom_margin, px(footer_height), px(width));
        if (root_ == nullptr || status_bar_ == nullptr) return false;
        status_autopilot_ = lv_image_create(root_);
        if (status_autopilot_ == nullptr) return false;
        lv_image_set_scale(status_autopilot_, 256);
        hide(status_autopilot_);
    }

    prepare_object(*root_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(background), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, LV_PART_MAIN);
    auto* scenery = root_;
    {
        // Compress the road projection vertically; sprites retain their aspect
        // ratio and the road/vehicle positions use the same shorter depth scale.
        scenery = create_region(*root_, px(48), scenery_height_px, px(800));
        if (scenery == nullptr) return false;
    }
    if (!create_perspective(
            *scenery, road_line_slots_, road_line_points_,
            outer_line_slots_, outer_line_points_)) {
        return false;
    }

    {
        power_track_ = scaled_box(*status_bar_, 200, 60, 400,
                                 12, speed_rail_marker, 6);
        if (power_track_ == nullptr) return false;
        align_object(power_track_, LV_ALIGN_CENTER, 0, -px(8));
    }
    power_fill_ = scaled_box(*power_track_, 200, 0, 1, 12, secondary_foreground, 6);
    if (power_fill_ == nullptr) {
        return false;
    }
    hide(power_fill_);

    {
        battery_group_ = scaled_box(*status_bar_, 24,
            24, 150, 32, background);
        if (battery_group_ == nullptr) return false;
        lv_obj_set_style_bg_opa(battery_group_, LV_OPA_TRANSP, LV_PART_MAIN);
        align_object(battery_group_, LV_ALIGN_LEFT_MID, px(24), -px(8));
        auto* body = scaled_box(*battery_group_, 0, 6,
            56, 20, 0x7C8589, 2);
        if (body == nullptr ||
            scaled_box(*body, 3, 3,
                       50, 14, 0x252A2D, 1) == nullptr ||
            scaled_box(*battery_group_, 56, 12,
                       4, 8, 0x7C8589, 1) == nullptr) return false;
        battery_fill_ = scaled_box(*body, 3, 3,
                                  50, 14, 0x5CBD68, 1);
        battery_label_ = lv_label_create(battery_group_);
        if (battery_fill_ == nullptr || battery_label_ == nullptr) return false;
        lv_obj_set_style_text_font(battery_label_, &tesla_headup_inter_medium_18, LV_PART_MAIN);
        lv_obj_set_style_text_color(battery_label_, lv_color_white(), LV_PART_MAIN);
        align_object(battery_label_, LV_ALIGN_TOP_LEFT, 58, 0);
        hide(battery_group_);
    }

    speed_limit_sign_ = lv_obj_create(root_);
    if (speed_limit_sign_ == nullptr) {
        return false;
    }
    prepare_object(*speed_limit_sign_);
    lv_obj_set_size(
        speed_limit_sign_, px(96),
        px(96));
    lv_obj_set_style_radius(
        speed_limit_sign_, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(
        speed_limit_sign_, lv_color_hex(speed_limit_white), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(speed_limit_sign_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(
        speed_limit_sign_, lv_color_hex(speed_limit_red), LV_PART_MAIN);
    lv_obj_set_style_border_width(
        speed_limit_sign_, px(10), LV_PART_MAIN);
    hide(speed_limit_sign_);

    initialize_speed_limit_sign(*speed_limit_sign_);

    for (std::size_t index = 0; index < text_slots_.size(); ++index) {
        auto*& text = text_slots_[index];
        auto* parent = (index == 2 || index == 3) ? status_bar_ : root_;
        text = lv_label_create(parent);
        if (text == nullptr) {
            return false;
        }
        lv_obj_set_style_text_color(
            text, lv_color_hex(foreground), LV_PART_MAIN);
        hide(text);
    }

    for (lv_obj_t*& image : image_slots_) {
        image = lv_image_create(root_);
        if (image == nullptr) {
            return false;
        }
        lv_image_set_scale(image, 192);
        hide(image);
    }
    for (std::size_t index = 0;
         index < blind_spot_vehicle_slots_.size();
         ++index) {
        lv_obj_t*& vehicle = blind_spot_vehicle_slots_[index];
        vehicle = lv_image_create(scenery);
        if (vehicle == nullptr) {
            return false;
        }
        lv_image_set_scale(vehicle, 192);
        lv_image_set_src(
            vehicle,
            &vehicle_image(static_cast<int>(index), false));
        hide(vehicle);
    }
    road_vehicle_ = lv_image_create(scenery);
    if (road_vehicle_ == nullptr) {
        return false;
    }
    lv_image_set_scale(road_vehicle_, 192);
    lv_image_set_src(road_vehicle_, &vehicle_image(-1, false));
    align_object(road_vehicle_, LV_ALIGN_CENTER, 0, road_y(51));
    last_animation_tick_ = lv_tick_get();
    road_animation_timer_ = lv_timer_create(
        road_animation_tick,
        animation_period_ms,
        this);
    if (road_animation_timer_ == nullptr) {
        return false;
    }
    return true;
}

bool LvglPerspectiveCanvas::ready() const noexcept {
    return root_ != nullptr;
}

void LvglPerspectiveCanvas::begin_frame() {
    // Record this frame's outputs without hiding unchanged retained widgets.
    // Transient hide/show and identical style writes otherwise repaint them.
    text_drawn_.fill(false);
    vehicle_drawn_.fill(false);
    power_drawn_ = battery_drawn_ = autopilot_drawn_ = assisted_lane_ = false;
    turn_signal_active_.fill(false);
    next_image_slot_ = 0;
    speed_drawn_this_frame_ = false;
    road_direction_ = 1;
}

void LvglPerspectiveCanvas::draw_text(
    const application::TextElement& element) {
    const auto index = text_slot(element.role);
    text_drawn_[index] = true;
    lv_obj_t& label = *text_slots_[index];
    const std::array<char, 24> storage = [&element] {
        std::array<char, 24> result{};
        const auto count = std::min(element.text.size(), result.size() - 1);
        std::copy_n(element.text.begin(), count, result.begin());
        return result;
    }();
    if (std::string_view{lv_label_get_text(&label)} != storage.data())
        lv_label_set_text(&label, storage.data());
    const bool primary = element.role == application::TextRole::PrimaryValue;
    if (primary) {
        speed_drawn_this_frame_ = true;
        displayed_speed_ = parse_speed(element.text);
        road_speed_kmh_ = displayed_speed_;
    } else if (element.role == application::TextRole::Unit) {
        road_speed_kmh_ =
            element.text == "mph"
                ? miles_per_hour_to_kilometres_per_hour(displayed_speed_)
                : displayed_speed_;
    } else if (element.role == application::TextRole::Gear) {
        if (element.text == "D") {
            road_direction_ = 1;
        } else if (element.text == "R") {
            road_direction_ = -1;
        } else {
            road_direction_ = 0;
        }
    }
    const lv_font_t* font =
        primary ? value_font(false)
                : element.role == application::TextRole::Unit ? &tesla_headup_inter_medium_18
                : element.role == application::TextRole::SpeedLimit ? value_font(true)
                : (element.role == application::TextRole::Gear ||
                   element.role == application::TextRole::SpeedLimit)
                      ? &tesla_headup_inter_medium_24
                      : footer_font();
    const auto color = [role = element.role] {
        switch (role) {
        case application::TextRole::PrimaryValue:
            return foreground;
        case application::TextRole::Unit:
        case application::TextRole::StatusInfo:
            return secondary_foreground;
        case application::TextRole::StatusWarning:
            return status_warning;
        case application::TextRole::StatusCritical:
            return status_critical;
        case application::TextRole::Gear:
            return foreground;
        case application::TextRole::SpeedLimit:
            return speed_limit_black;
        }
        return secondary_foreground;
    }();
    if (lv_obj_get_style_text_font(&label, LV_PART_MAIN) != font)
        lv_obj_set_style_text_font(&label, font, LV_PART_MAIN);
    if (!lv_color_eq(lv_obj_get_style_text_color(&label, LV_PART_MAIN), lv_color_hex(color)))
        lv_obj_set_style_text_color(&label, lv_color_hex(color), LV_PART_MAIN);

    switch (element.role) {
    case application::TextRole::PrimaryValue:
        align_object(&label, LV_ALIGN_TOP_LEFT, px(20),
                     px(23) + speed_group_top_clearance);
        break;
    case application::TextRole::Unit: {
        lv_obj_update_layout(root_);
        const lv_obj_t& speed = *text_slots_.front();
        constexpr std::int32_t unit_gap = 3;
        lv_obj_set_pos(
            &label,
            lv_obj_get_x(&speed) + lv_obj_get_width(&speed) + px(unit_gap),
            lv_obj_get_y(&speed) +
                text_ink_bounds(value_font(false), lv_label_get_text(&speed))[1] -
                text_ink_bounds(font, element.text)[1]);
        break;
    }
    case application::TextRole::StatusInfo:
    case application::TextRole::StatusWarning:
    case application::TextRole::StatusCritical:
        align_object(&label, LV_ALIGN_LEFT_MID, px(24), -px(8));
        break;
    case application::TextRole::Gear:
        align_object(&label, LV_ALIGN_RIGHT_MID, px(-24), -px(8));
        break;
    case application::TextRole::SpeedLimit:
        set_speed_limit_sign_unrestricted(*speed_limit_sign_, element.unrestricted_speed_limit, px(10));
        align_object(speed_limit_sign_, LV_ALIGN_TOP_RIGHT,
            px(-24), px(32) + speed_group_top_clearance);
        lv_obj_update_layout(root_);
        align_object(&label, LV_ALIGN_TOP_LEFT,
            lv_obj_get_x(speed_limit_sign_) +
                (lv_obj_get_width(speed_limit_sign_) - lv_obj_get_width(&label)) / 2,
            lv_obj_get_y(speed_limit_sign_) +
                (lv_obj_get_height(speed_limit_sign_) - lv_obj_get_height(&label)) / 2);
        show(*speed_limit_sign_);
        break;
    }
    show(label);
}

void LvglPerspectiveCanvas::draw_power(const application::PowerBarElement& element) {
    const auto level = std::clamp<std::int32_t>(element.permille, -1000, 1000);
    if (level == 0 || power_fill_ == nullptr) {
        return;
    }
    power_drawn_ = true;
    const auto magnitude = level < 0 ? -level : level;
    const int width = std::max<std::int32_t>(1, (magnitude * 200 + 500) / 1000);
    lv_obj_set_pos(power_fill_, px(level > 0 ? 200 - width : 200), 0);
    lv_obj_set_size(power_fill_, px(width), px(12));
    const auto color = lv_color_hex(level > 0 ? secondary_foreground : 0x5CBD68U);
    if (!lv_color_eq(lv_obj_get_style_bg_color(power_fill_, 0), color))
        lv_obj_set_style_bg_color(power_fill_, color, 0);
    show(*power_fill_);
}

void LvglPerspectiveCanvas::draw_symbol(
    const application::SymbolElement& element) {
    if (element.role == application::SymbolRole::TurnSignal) {
        if (element.symbol == application::Symbol::LeftArrow) {
            turn_signal_active_[0] = true;
            set_image_source(
                blind_spot_vehicle_slots_[0],
                &vehicle_image(0, true));
        } else if (element.symbol == application::Symbol::RightArrow) {
            turn_signal_active_[1] = true;
            set_image_source(
                blind_spot_vehicle_slots_[1],
                &vehicle_image(1, true));
        }
    }

    const auto* descriptor = symbol_image(element.symbol);
    if (!element.visible || descriptor == nullptr) {
        return;
    }
    const bool footer_icon = element.role == application::SymbolRole::Autopilot;
    if (!footer_icon && next_image_slot_ >= image_slots_.size()) {
        return;
    }

    lv_obj_t& image = footer_icon ? *status_autopilot_ : *image_slots_[next_image_slot_++];
    set_image_source(&image, descriptor);
    const auto opacity = static_cast<lv_opa_t>(
        element.role == application::SymbolRole::TurnSignal && !element.illuminated
            ? LV_OPA_50 : LV_OPA_COVER);
    if (lv_obj_get_style_image_opa(&image, LV_PART_MAIN) != opacity)
        lv_obj_set_style_image_opa(&image, opacity, LV_PART_MAIN);
    if (footer_icon) autopilot_drawn_ = true;
    if (element.role == application::SymbolRole::Autopilot &&
        element.symbol == application::Symbol::Autopilot) assisted_lane_ = true;
    if (footer_icon) {
        show(image);
        return; // Positioned relative to the final unit label in end_frame().
    }

    std::array<std::int16_t, 2> position{element.horizontal_offset, element.vertical_offset};
    {
        if (element.role == application::SymbolRole::TurnSignal)
            position = {static_cast<std::int16_t>((element.symbol == application::Symbol::LeftArrow ? -1 : 1) *
                           px(100)),
                        static_cast<std::int16_t>(-px(150) - (lv_obj_get_style_height(root_, 0) - px(driving_height)) / 2)};
        else position[0] = 370;
    }
    align_object(
        &image,
        LV_ALIGN_CENTER,
        position[0],
        position[1]);


    show(image);
}

void LvglPerspectiveCanvas::draw_edge_gradient(
    const application::EdgeGradientElement& element) {
    const auto vehicle_index =
        element.edge == application::DisplayEdge::Left ? 0U : 1U;
    vehicle_drawn_[vehicle_index] = true;
    lv_obj_t& vehicle = *blind_spot_vehicle_slots_[vehicle_index];
    align_object(
        &vehicle,
        LV_ALIGN_CENTER,
        static_cast<std::int16_t>((element.edge == application::DisplayEdge::Left ? -1 : 1) *
                                 px(150)),
        road_y(107));
    show(vehicle);
}

void LvglPerspectiveCanvas::draw_battery(const application::BatteryChargeElement& element) {
    if (battery_group_ == nullptr || element.percent > 100) return;
    battery_drawn_ = true;
    const auto percent = element.percent;
    const auto width = ((50) * percent + 50) / 100;
    lv_obj_set_width(battery_fill_, px(width));
    const auto color = lv_color_hex(percent <= 20 ? 0xFFB000 : 0x5CBD68);
    if (!lv_color_eq(lv_obj_get_style_bg_color(battery_fill_, LV_PART_MAIN), color))
        lv_obj_set_style_bg_color(battery_fill_, color, LV_PART_MAIN);
    if (width == 0) hide(battery_fill_);
    else show(*battery_fill_);
    // Small bounded stack buffer: no heap formatting or per-frame widget allocation.
    char text[5]{};
    unsigned index = 0;
    if (percent == 100) text[index++] = '1';
    if (percent >= 10) text[index++] = static_cast<char>('0' + (percent / 10) % 10);
    text[index++] = static_cast<char>('0' + percent % 10);
    text[index++] = '%';
    if (std::string_view{lv_label_get_text(battery_label_)} != text)
        lv_label_set_text(battery_label_, text);
    // Match Minimalistic's white 18px text and center its painted glyphs on the
    // footer row instead of using the font's asymmetric line padding.
    const auto ink = text_ink_bounds(&tesla_headup_inter_medium_18, text);
    align_object(battery_label_, LV_ALIGN_TOP_LEFT, 58,
        px(32) / 2 - (ink[0] + ink[1]) / 2);
    show(*battery_group_);
}

void LvglPerspectiveCanvas::end_frame() {
    for (std::size_t index = 0; index < text_slots_.size(); ++index)
        if (!text_drawn_[index]) hide(text_slots_[index]);
    for (std::size_t index = next_image_slot_; index < image_slots_.size(); ++index)
        hide(image_slots_[index]);
    for (std::size_t side = 0; side < blind_spot_vehicle_count; ++side)
        if (!vehicle_drawn_[side]) hide(blind_spot_vehicle_slots_[side]);
    if (!text_drawn_[text_slot(application::TextRole::SpeedLimit)]) hide(speed_limit_sign_);
    if (!power_drawn_) hide(power_fill_);
    if (!battery_drawn_) hide(battery_group_);
    if (!autopilot_drawn_) hide(status_autopilot_);

    // Keep warning sources stable across frames. Resetting red to gray in
    // begin_frame and back to red during rendering repeatedly reopened images.
    for (std::size_t side = 0; side < blind_spot_vehicle_count; ++side) {
        set_image_source(blind_spot_vehicle_slots_[side],
            &vehicle_image(static_cast<int>(side),
                           turn_signal_active_[side]));
    }
    // Connection/data warnings take precedence over battery in the left footer.
    // Healthy Ready + fresh traffic emits no status text; only then is the
    // fresh battery widget shown. Resolve after every feature, independent of order.
    if (!lv_obj_has_flag(text_slots_[text_slot(application::TextRole::StatusInfo)], LV_OBJ_FLAG_HIDDEN))
        hide(battery_group_);
    // Only a currently rendered, fresh P observation selects the parked view.
    // Missing/disabled gear must not leave a previous Park scene latched.
    const auto* gear = text_slots_[text_slot(application::TextRole::Gear)];
    const bool parked = !lv_obj_has_flag(gear, LV_OBJ_FLAG_HIDDEN) &&
                        std::string_view{lv_label_get_text(gear)} == "P";
    if (parked) {
        hide(text_slots_[text_slot(application::TextRole::PrimaryValue)]);
        hide(text_slots_[text_slot(application::TextRole::Unit)]);
        hide(text_slots_[text_slot(application::TextRole::SpeedLimit)]);
        hide(speed_limit_sign_);
        hide(power_track_);
    } else {
        show(*power_track_);
    }
    // Resolve after all feature outputs so changing digit counts and draw
    // order cannot leave the badge anchored to a previous speed width.
    auto* speed = text_slots_[text_slot(application::TextRole::PrimaryValue)];
    auto* unit = text_slots_[text_slot(application::TextRole::Unit)];
    if (autopilot_drawn_ && !lv_obj_has_flag(speed, LV_OBJ_FLAG_HIDDEN) &&
        !lv_obj_has_flag(unit, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_update_layout(root_);
        const auto ink = text_ink_bounds(lv_obj_get_style_text_font(unit, LV_PART_MAIN),
                                         lv_label_get_text(unit));
        align_object(status_autopilot_, LV_ALIGN_TOP_LEFT,
            lv_obj_get_x(unit) + (lv_obj_get_width(unit) - lv_obj_get_width(status_autopilot_)) / 2,
            lv_obj_get_y(unit) + ink[0] - lv_obj_get_height(status_autopilot_) - 8);
    } else {
        hide(status_autopilot_);
    }
    if (parked)
        for (auto* vehicle : blind_spot_vehicle_slots_) hide(vehicle);
    for (auto* line : road_line_slots_) {
        if (line != nullptr) {
            if (parked) hide(line);
            else show(*line);
        }
    }
    const std::size_t rows = juniper_rows;
    // Apply only the final color, without resetting an active blue/red lane
    // to white at the start of every telemetry frame.
    for (std::size_t index = 0; index < rows * 2; ++index) {
        const bool warning = turn_signal_active_[index / rows] &&
            !lv_obj_has_flag(blind_spot_vehicle_slots_[index / rows], LV_OBJ_FLAG_HIDDEN);
        const auto color = lv_color_hex(warning ? blind_spot_red :
            assisted_lane_ ? autopilot_blue : lane_foreground);
        if (!lv_color_eq(lv_obj_get_style_line_color(road_line_slots_[index], LV_PART_MAIN), color))
            lv_obj_set_style_line_color(road_line_slots_[index], color, LV_PART_MAIN);
    }
    for (std::size_t index = 0; index < outer_line_slots_.size(); ++index) {
        auto* line = outer_line_slots_[index];
        if (line == nullptr) continue;
        const auto* vehicle = blind_spot_vehicle_slots_[index / rows];
        if (parked || lv_obj_has_flag(vehicle, LV_OBJ_FLAG_HIDDEN)) hide(line);
        else show(*line);
    }
    const auto& ego_image = vehicle_image(-1, false, parked);
    set_image_source(road_vehicle_, &ego_image);
    {
        if (parked) align_object(road_vehicle_, LV_ALIGN_BOTTOM_MID, 0,
            (ego_image.header.h + 4) / 8);
        else align_object(road_vehicle_, LV_ALIGN_CENTER, 0, road_y(51));
    }
    if (!speed_drawn_this_frame_) {
        road_speed_kmh_ = 0;
    }
    // LVGL invalidates changed widgets and line bounds itself. Invalidating
    // both regions here repainted every sprite and label for a power update.
}

}  // namespace tesla_headup::platform
