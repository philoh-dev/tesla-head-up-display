#include "test.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/lvgl_dashboard_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/lvgl_pixel_orbit.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_font.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/indicator_images.hpp"
#include "tesla_headup/adapters/dashkit_tesla/dashkit_telemetry_ingestor.hpp"
#include "tesla_headup/application/dashboard/centered_vehicle_speed.hpp"
#include "tesla_headup/application/dashboard/speed_limit_indicator.hpp"
#include "tesla_headup/application/hud_runtime/speed_limit_presenter.hpp"
#include "tesla_headup/application/hud_runtime/power_presenter.hpp"
#include <array>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace {
using namespace tesla_headup;
struct Session {
    lv_display_t* display;
    platform::LvglDashboardCanvas canvas;
    std::vector<std::uint16_t> pixels;
    std::vector<std::uint16_t> buffer;
    Session(int width = 600, int height = 450)
        : pixels(width * height), buffer(width * 8) {
        lv_init();
        display = lv_display_create(width, height);
        lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
        lv_display_set_user_data(display, this);
        lv_display_set_buffers(display, buffer.data(), nullptr, buffer.size() * sizeof(buffer[0]), LV_DISPLAY_RENDER_MODE_PARTIAL);
        lv_display_set_flush_cb(display, [](lv_display_t* display, const lv_area_t* area, std::uint8_t* bytes) {
            auto& session = *static_cast<Session*>(lv_display_get_user_data(display));
            auto* source = reinterpret_cast<const std::uint16_t*>(bytes);
            for (int y = area->y1; y <= area->y2; ++y)
                for (int x = area->x1; x <= area->x2; ++x)
                    session.pixels[y * lv_display_get_horizontal_resolution(display) + x] = *source++;
            lv_display_flush_ready(display);
        });
        CHECK(canvas.initialize(*display));
        (void)canvas.select_layout(platform::DashboardLayout::Minimalistic);
    }
    ~Session() { canvas.shutdown(); lv_display_delete(display); lv_deinit(); }
    lv_obj_t* root() { return lv_obj_get_child(lv_display_get_screen_active(display), 0); }
    lv_obj_t* label(int slot) { return lv_obj_get_child_by_type(root(), slot, &lv_label_class); }
    lv_obj_t* power_track() {
        for (std::uint32_t i = 0; i < lv_obj_get_child_count(root()); ++i) {
            auto* child = lv_obj_get_child(root(), i);
            if (lv_color_eq(lv_obj_get_style_bg_color(child, 0), lv_color_hex(0x2B3236)))
                return child;
        }
        return nullptr;
    }
    void frame(std::string_view speed) {
        canvas.begin_frame();
        canvas.draw_text({.text=speed, .role=application::TextRole::PrimaryValue});
        canvas.draw_text({.text="km/h", .role=application::TextRole::Unit});
        canvas.draw_text({.text="130", .role=application::TextRole::SpeedLimit});
        canvas.draw_text({.text="D", .role=application::TextRole::Gear});
        canvas.draw_battery({.percent=100});
        canvas.draw_edge_gradient({.edge=application::DisplayEdge::Left});
        canvas.draw_edge_gradient({.edge=application::DisplayEdge::Right});
        canvas.draw_symbol({.symbol=application::Symbol::LeftArrow});
        canvas.draw_symbol({.symbol=application::Symbol::RightArrow});
        canvas.end_frame();
    }
};
}

TEST_CASE("Waveshare Minimalistic fits the 600x450 panel through startup and speed changes") {
    Session session{600, 450};
    session.frame("88");
    CHECK_EQ(lv_obj_get_style_text_font(session.label(0), 0), &tesla_headup_inter_regular_160);
    session.canvas.begin_frame();
    session.canvas.draw_text({.text="CONNECTING", .role=application::TextRole::StatusInfo});
    session.canvas.end_frame();
    for (const auto speed : {"0", "88", "135", "400"}) {
        session.frame(speed);
        lv_refr_now(session.display);
        auto* speed_label = session.label(0);
        CHECK_EQ(lv_obj_get_style_text_font(speed_label, 0), &tesla_headup_inter_regular_160);
        CHECK(lv_obj_get_x(speed_label) >= 80);
        CHECK(lv_obj_get_x(speed_label) + lv_obj_get_width(speed_label) < 520);
        auto* sign = lv_obj_get_child(session.root(), 0);
        CHECK_EQ(lv_obj_get_width(sign), 72);
        CHECK_EQ(lv_obj_get_height(sign), 72);
        CHECK(lv_obj_get_y(sign) >= 37);
        CHECK(lv_obj_get_y(sign) + lv_obj_get_height(sign) < 117);
        CHECK(lv_obj_get_y(session.label(3)) > 300);
        CHECK(lv_obj_get_y(session.label(3)) < 350);
        CHECK_EQ(lv_obj_get_y(session.power_track()), 319);
        CHECK(std::all_of(session.pixels.begin() + 335 * 600, session.pixels.end(),
            [](auto pixel) { return pixel == 0; }));
    }
}

TEST_CASE("Minimalistic hides speed and the complete power track only for a fresh Park gear") {
    Session session;
    for (const auto gear : {"D", "P", "R", "P", ""}) {
        session.canvas.begin_frame();
        session.canvas.draw_text({.text="0", .role=application::TextRole::PrimaryValue});
        session.canvas.draw_text({.text="km/h", .role=application::TextRole::Unit});
        session.canvas.draw_text({.text="80", .role=application::TextRole::SpeedLimit});
        if (std::string_view{gear} != "")
            session.canvas.draw_text({.text=gear, .role=application::TextRole::Gear});
        session.canvas.draw_power({.permille=-500});
        session.canvas.end_frame();
        const bool parked = std::string_view{gear} == "P";
        CHECK_EQ(lv_obj_has_flag(session.label(0), LV_OBJ_FLAG_HIDDEN), parked);
        CHECK_EQ(lv_obj_has_flag(session.label(1), LV_OBJ_FLAG_HIDDEN), parked);
        CHECK_EQ(lv_obj_has_flag(session.power_track(), LV_OBJ_FLAG_HIDDEN), parked);
        CHECK_EQ(lv_obj_has_flag(session.label(4), LV_OBJ_FLAG_HIDDEN), parked);
        CHECK_EQ(lv_obj_has_flag(lv_obj_get_child(session.root(), 0), LV_OBJ_FLAG_HIDDEN), parked);
        lv_obj_t* car = nullptr;
        for (unsigned i = 0; i < lv_obj_get_child_count(session.root()); ++i) {
            auto* object = lv_obj_get_child(session.root(), i);
            if (lv_obj_check_type(object, &lv_image_class) &&
                lv_image_get_src(object) == &platform::assets::perspective_park_image) car = object;
        }
        CHECK(car);
        CHECK_EQ(lv_obj_has_flag(car, LV_OBJ_FLAG_HIDDEN), !parked);
    }
}

TEST_CASE("Minimalistic centers speed-limit digits and keeps the sign above either speed unit") {
    Session session;
    // Check the very first telemetry frame as well as subsequent updates.
    for (const auto unit : {"km/h", "mph"}) {
        for (const auto speed : {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
                                 "10", "11", "19", "88", "99", "100", "111", "135", "400"}) {
            for (const auto limit : {"5", "50", "130", "150"}) {
                session.canvas.begin_frame();
                session.canvas.draw_text({.text=speed, .role=application::TextRole::PrimaryValue});
                session.canvas.draw_text({.text=unit, .role=application::TextRole::Unit});
                session.canvas.draw_text({.text=limit, .role=application::TextRole::SpeedLimit});
                session.canvas.draw_symbol({.symbol=application::Symbol::Autopilot,
                    .role=application::SymbolRole::Autopilot, .visible=true,
                    .illuminated=std::string_view{limit} == "50"});
                session.canvas.end_frame();
                lv_refr_now(session.display);
                auto* sign = lv_obj_get_child(session.root(), 0);
                const int x = lv_obj_get_x(sign), y = lv_obj_get_y(sign);
                CHECK_EQ(y, 37);
                const int diameter = lv_obj_get_width(sign);
                auto* unit_label = session.label(1);
                CHECK(std::abs((2 * x + diameter) -
                    (2 * lv_obj_get_x(unit_label) + lv_obj_get_width(unit_label))) <= 3);
                CHECK(y + diameter < lv_obj_get_y(unit_label));
                auto* speed_label = session.label(0);
                int first_speed_row = 450;
                for (int py = std::max(0, lv_obj_get_y(speed_label));
                     py < lv_obj_get_y(speed_label) + lv_obj_get_height(speed_label); ++py) {
                    for (int px = lv_obj_get_x(speed_label);
                         px < lv_obj_get_x(speed_label) + lv_obj_get_width(speed_label); ++px) {
                        if (session.pixels[py * 600 + px] == 0xFFFF)
                            first_speed_row = std::min(first_speed_row, py);
                    }
                }
                CHECK(first_speed_row >= y);
                CHECK(first_speed_row < y + 12); // Natural glyph overshoot stays inside the fixed envelope.

                // Inspect painted black digit pixels inside the white disc,
                // independent of the font metrics used to place the label.
                int left = 600, right = -1, top = 450, bottom = -1;
                for (int dy = 7; dy < diameter - 7; ++dy) {
                    for (int dx = 7; dx < diameter - 7; ++dx) {
                        const int cx = 2 * dx + 1 - diameter;
                        const int cy = 2 * dy + 1 - diameter;
                        if (cx * cx + cy * cy > (diameter - 14) * (diameter - 14)) continue;
                        if (session.pixels[(y + dy) * 600 + x + dx] != 0) continue;
                        left = std::min(left, x + dx); right = std::max(right, x + dx);
                        top = std::min(top, y + dy); bottom = std::max(bottom, y + dy);
                    }
                }
                CHECK(right >= left);
                CHECK(std::abs(left + right - (2 * x + diameter - 1)) <= 2);
                CHECK(std::abs(top + bottom - (2 * y + diameter - 1)) <= 2);
            }
        }
    }
}
