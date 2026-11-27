#include "test.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/lvgl_dashboard_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/lvgl_pixel_orbit.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_font.hpp"
#include "tesla_headup/adapters/dashkit_tesla/dashkit_telemetry_ingestor.hpp"
#include "tesla_headup/application/dashboard/centered_vehicle_speed.hpp"
#include "tesla_headup/application/dashboard/speed_limit_indicator.hpp"
#include "tesla_headup/application/hud_runtime/speed_limit_presenter.hpp"
#include "tesla_headup/application/hud_runtime/power_presenter.hpp"
#include <array>
#include <algorithm>
#include <cstdio>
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
        (void)canvas.select_layout(platform::DashboardLayout::TrueHud);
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

TEST_CASE("Waveshare True HUD fits the 600x450 panel through startup and speed changes") {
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
        CHECK(lv_obj_get_y(sign) >= 90);
        CHECK(lv_obj_get_y(sign) + lv_obj_get_height(sign) < 180);
        CHECK(lv_obj_get_y(session.label(3)) > 350);
        CHECK(lv_obj_get_y(session.power_track()) > 350);
    }
}
