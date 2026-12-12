#include "test.hpp"
#include "lvgl_sdl_display.hpp"
#include "tesla_headup/application/dashboard/dashboard.hpp"
#include "tesla_headup/application/dashboard/centered_vehicle_speed.hpp"
#include "tesla_headup/application/dashboard/speed_limit_indicator.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/indicator_images.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/lvgl_pixel_orbit.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_font.hpp"
#include "tesla_headup/adapters/dashkit_tesla/dashkit_telemetry_ingestor.hpp"
#include "tesla_headup/application/hud_runtime/speed_limit_presenter.hpp"
#include "tesla_headup/application/hud_runtime/dashboard_render_scheduler.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <vector>

namespace {
using tesla_headup::simulator::LvglSdlDisplay;
using tesla_headup::simulator::PreviewOptions;

PreviewOptions parse(std::initializer_list<const char*> arguments) {
    return PreviewOptions::parse(static_cast<int>(arguments.size()), arguments.begin());
}

class Fixture {
public:
    explicit Fixture(PreviewOptions options = {}, bool expect_ready = true) : options_(options) {
        SDL_SetMainReady();
        CHECK_EQ(SDL_Init(SDL_INIT_VIDEO), 0);
        surface_ = SDL_CreateRGBSurfaceWithFormat(0, options.output_width(),
            options.output_height(), 16, SDL_PIXELFORMAT_RGB565);
        CHECK(surface_);
        renderer_ = SDL_CreateSoftwareRenderer(surface_);
        CHECK(renderer_);
        display = std::make_unique<LvglSdlDisplay>(*renderer_, options);
        CHECK_EQ(display->ready(), expect_ready);
        if (expect_ready && !options.preview_perspective && !options.calibration_grid)
            (void)display->canvas().select_layout(tesla_headup::platform::DashboardLayout::Minimalistic);
        lv_tick_set_cb([]() -> std::uint32_t { return 0; });
        display->set_projection_mirrored(false);
    }
    ~Fixture() {
        display.reset();
        SDL_DestroyRenderer(renderer_);
        SDL_FreeSurface(surface_);
        SDL_Quit();
    }
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    [[nodiscard]] std::vector<std::uint16_t> pixels() const {
        std::vector<std::uint16_t> frame(
            static_cast<std::size_t>(options_.output_width()) * options_.output_height());
        CHECK_EQ(SDL_RenderReadPixels(renderer_, nullptr, SDL_PIXELFORMAT_RGB565,
            frame.data(), options_.output_width() * 2), 0);
        return frame;
    }
    std::unique_ptr<LvglSdlDisplay> display;

private:
    PreviewOptions options_;
    SDL_Surface* surface_{nullptr};
    SDL_Renderer* renderer_{nullptr};
};

void draw(LvglSdlDisplay& display, std::string_view speed = "135") {
    using namespace tesla_headup::application;
    auto& canvas = display.canvas();
    canvas.begin_frame();
    canvas.draw_text({FeatureId::VehicleSpeed, speed, TextRole::PrimaryValue});
    canvas.draw_text({FeatureId::VehicleSpeed, "km/h", TextRole::Unit});
    canvas.draw_text({FeatureId::SelectedGear, "D", TextRole::Gear});
    canvas.draw_symbol({FeatureId::TurnSignals, Symbol::LeftArrow, SymbolRole::TurnSignal,
        Anchor::Center, -175, -58, 32, 30, true, true});
    canvas.draw_symbol({FeatureId::Autopilot, Symbol::Autopilot, SymbolRole::Autopilot,
        Anchor::Center, -175, 60, 32, 30, true, true});
    canvas.end_frame();
    display.refresh();
}

TEST_CASE("Perspective and Minimalistic paint identical battery icons and labels") {
    constexpr std::array levels{0, 1, 20, 21, 51, 100, -1};
    std::array<std::vector<std::uint16_t>, levels.size()> reference;
    for (bool perspective : {false, true}) {
        PreviewOptions options;
        options.preview_perspective = perspective;
        Fixture fixture{options};
        auto& canvas = fixture.display->canvas();
        const int left = perspective ? 18 : 37;
        for (std::size_t i = 0; i < levels.size(); ++i) {
            const int percent = levels[i];
            canvas.begin_frame();
            if (percent >= 0)
                canvas.draw_battery({.percent=static_cast<std::uint8_t>(percent)});
            canvas.end_frame();
            fixture.display->refresh();
            const auto frame = fixture.pixels();
            std::vector<std::uint16_t> battery;
            for (int y = 301; y < 344; ++y) {
                const auto row = frame.begin() + y * 600;
                CHECK(std::all_of(row, row + left, [](auto p) { return p == 0; }));
                battery.insert(battery.end(), row + left, row + left + 112);
            }
            if (percent < 0)
                CHECK(std::all_of(battery.begin(), battery.end(), [](auto p) { return p == 0; }));
            else {
                CHECK_EQ(frame[322 * 600 + left], lv_color_to_u16(lv_color_hex(0x7C8589)));
                const auto fill = percent <= 1 ? 0x252A2D : percent <= 20 ? 0xFFB000 : 0x5CBD68;
                CHECK_EQ(frame[322 * 600 + left + 3], lv_color_to_u16(lv_color_hex(fill)));
            }
            if (perspective) CHECK(battery == reference[i]);
            else reference[i] = battery;
        }
    }
}

TEST_CASE("Waveshare simulator renders all 600x450 pixels and mirrors the completed frame") {
    const auto options = parse({"simulator", "--waveshare"});
    CHECK(options.error.empty());
    CHECK_EQ(options.output_width(), 600);
    CHECK_EQ(options.output_height(), 450);
    Fixture fixture{options};
    draw(*fixture.display, "400");
    const auto direct = fixture.pixels();
    CHECK_EQ(direct.size(), 600U * 450U);
    CHECK(std::any_of(direct.begin(), direct.end(), [](auto pixel) { return pixel != 0; }));
    fixture.display->set_projection_mirrored(true);
    fixture.display->refresh();
    const auto mirrored = fixture.pixels();
    for (int y = 0; y < 450; ++y) {
        for (int x = 0; x < 600; ++x) {
            CHECK_EQ(mirrored[y * 600 + x], direct[y * 600 + 599 - x]);
        }
    }
}

TEST_CASE("Waveshare simulator rejects incompatible RGB modes") {
    for (const auto arguments : {
        std::initializer_list<const char*>{"simulator", "--waveshare", "--rgb"},
        {"simulator", "--waveshare", "--rgb-diagnostics"},
        {"simulator", "--waveshare", "--origin-x", "0"}}) {
        CHECK(!parse(arguments).error.empty());
    }
}

TEST_CASE("horizontal swipe recognition ignores taps vertical motion slow drags and multiple fingers") {
    using tesla_headup::platform::SwipeGesture;
    SwipeGesture swipe;
    CHECK(!swipe.update(1, 100, 200, 0));
    CHECK(!swipe.update(0, 100, 200, 100)); // Tap.
    CHECK(!swipe.update(1, 100, 200, 200));
    CHECK(!swipe.update(1, 110, 320, 300));
    CHECK(!swipe.update(0, 110, 320, 400)); // Vertical.
    CHECK(!swipe.update(1, 100, 200, 500));
    CHECK(!swipe.update(1, 300, 210, 600));
    CHECK(swipe.update(0, 300, 210, 700));
    CHECK(!swipe.update(0, 300, 210, 710)); // One switch per release.
    CHECK(!swipe.update(1, 300, 200, 800));
    CHECK(!swipe.update(1, 100, 210, 900));
    CHECK(swipe.update(0, 100, 210, 1000)); // Other direction.
    CHECK(!swipe.update(1, 100, 200, 1100));
    CHECK(!swipe.update(1, 300, 200, 2700));
    CHECK(!swipe.update(0, 300, 200, 2800)); // Slow.
    CHECK(!swipe.update(1, 100, 200, 3000));
    CHECK(!swipe.update(2, 200, 200, 3100));
    CHECK(!swipe.update(1, 300, 200, 3200));
    CHECK(!swipe.update(0, 300, 200, 3300));
    CHECK(!swipe.update(1, 100, 200, 3400));
    swipe.cancel(); // I2C failure.
    CHECK(!swipe.update(1, 300, 200, 3500));
    CHECK(!swipe.update(0, 300, 200, 3600));
    CHECK(!swipe.update(1, 100, 200, UINT32_MAX - 100));
    CHECK(!swipe.update(1, 300, 200, 0));
    CHECK(swipe.update(0, 300, 200, 100)); // Clock wrap.
}

TEST_CASE("Waveshare swipes switch both HUDs repeatedly through the same dashboard output port") {
    using namespace tesla_headup;
    Fixture fixture{parse({"simulator", "--waveshare"})};
    auto& canvas = fixture.display->canvas();
    CHECK(canvas.select_layout(platform::DashboardLayout::Minimalistic) ||
          canvas.layout() == platform::DashboardLayout::Minimalistic);
    application::CenteredVehicleSpeed speed;
    speed.set_speed(domain::VehicleSpeed::from_kilometres_per_hour(88).value());
    application::Dashboard dashboard{canvas};
    application::SpeedLimitIndicator limit;
    CHECK(dashboard.add_feature(speed));
    CHECK(dashboard.add_feature(limit));
    dashboard.render();
    fixture.display->refresh();
    const auto initial = fixture.pixels();
    auto* screen = lv_display_get_screen_active(lv_display_get_default());
    for (unsigned cycle = 0; cycle < 12; ++cycle) {
        const auto now = cycle * 1000;
        CHECK(!canvas.touch(1, 400, 200, now));
        CHECK(!canvas.touch(1, 100, 210, now + 100));
        CHECK(canvas.touch(0, 100, 210, now + 200));
        CHECK_EQ(canvas.layout(), platform::DashboardLayout::Perspective);
        CHECK(canvas.take_layout_changed());
        CHECK(!canvas.take_layout_changed());
        dashboard.render();
        fixture.display->refresh();
        const auto road = fixture.pixels();
        CHECK(road != initial);
        CHECK_EQ(road[50 * 600 + 300], 0U); // Black stage background.
        CHECK(std::count(road.begin(), road.end(),
            lv_color_to_u16(lv_color_hex(0xE02020))) > 100); // Red speed-limit ring.
        CHECK(platform::assets::perspective_vehicle_image.data != nullptr);
        CHECK_EQ(lv_obj_get_child_count(screen), 1U);
        CHECK(!canvas.touch(1, 100, 200, now + 300));
        CHECK(!canvas.touch(1, 400, 210, now + 400));
        CHECK(canvas.touch(0, 400, 210, now + 500));
        CHECK_EQ(canvas.layout(), platform::DashboardLayout::Minimalistic);
        dashboard.render();
        fixture.display->refresh();
        CHECK(fixture.pixels() == initial); // Same telemetry after every switch.
        CHECK(platform::assets::perspective_park_image.data != nullptr); // Both layouts now retain this shared asset.
        CHECK_EQ(lv_obj_get_child_count(screen), 1U);
    }
    canvas.shutdown();
    CHECK(platform::assets::perspective_park_image.data == nullptr);
    CHECK(platform::assets::perspective_vehicle_image.data == nullptr);
}

TEST_CASE("Juniper Perspective keeps a red sign with assist and separates footer power from its badge") {
    using namespace tesla_headup;
    Fixture fixture{parse({"simulator", "--waveshare"})};
    auto& canvas = fixture.display->canvas();
    CHECK(canvas.select_layout(platform::DashboardLayout::Perspective));
    static std::uint32_t clock = 0;
    clock = 0;
    lv_tick_set_cb([] { return clock; });
    const auto render = [&](int power, std::string_view gear) {
        using namespace application;
        canvas.begin_frame();
        canvas.draw_text({.text="130", .role=TextRole::PrimaryValue});
        canvas.draw_text({.text="km/h", .role=TextRole::Unit});
        canvas.draw_text({.text="130", .role=TextRole::SpeedLimit});
        canvas.draw_text({.text=gear, .role=TextRole::Gear});
        canvas.draw_symbol({.symbol=Symbol::Autopilot, .role=SymbolRole::Autopilot,
                            .visible=true, .illuminated=true});
        canvas.draw_power({.permille=static_cast<std::int16_t>(power)});
        canvas.draw_battery({.percent=51});
        canvas.draw_edge_gradient({.edge=DisplayEdge::Left});
        canvas.draw_edge_gradient({.edge=DisplayEdge::Right});
        canvas.end_frame();
        fixture.display->refresh();
        return fixture.pixels();
    };
    const auto positive = render(500, "D");
    unsigned red_sign = 0;
    for (int y = 24; y < 96; ++y)
        for (int x = 510; x < 582; ++x)
            red_sign += positive[y * 600 + x] == lv_color_to_u16(lv_color_hex(0xE02020));
    CHECK(red_sign > 500);
    unsigned lane_dashes = 0;
    bool previous_blue_row = false;
    for (int y = 80; y < 290; ++y) {
        bool blue_row = false;
        for (int x = 225; x < 278; ++x) {
            const auto pixel = positive[y * 600 + x];
            const int red = ((pixel >> 11) & 31) * 255 / 31;
            const int green = ((pixel >> 5) & 63) * 255 / 63;
            const int blue = (pixel & 31) * 255 / 31;
            blue_row = blue_row || (blue > 15 && blue > red + 10 && blue > green + 5);
        }
        if (blue_row && !previous_blue_row) ++lane_dashes;
        previous_blue_row = blue_row;
    }
    CHECK_EQ(lane_dashes, 4U); // Live Rive photo: four longer feathered markings.
    CHECK_EQ(positive[322 * 600 + 260], lv_color_to_u16(lv_color_hex(0xB8C1C5)));
    unsigned bar_width = 0;
    for (int x = 150; x < 450; ++x)
        if (positive[322 * 600 + x] != 0) ++bar_width;
    CHECK_EQ(bar_width, 300U);
    unsigned bar_height = 0;
    for (int y = 310; y < 335; ++y)
        if (positive[y * 600 + 200] == lv_color_to_u16(lv_color_hex(0x2B3236))) ++bar_height;
    CHECK_EQ(bar_height, 9U);
    CHECK(std::all_of(positive.begin() + 335 * 600, positive.end(),
        [](auto pixel) { return pixel == 0; })); // Original 45px spacer plus 50px extra clearance.
    const auto regen = render(-500, "D");
    CHECK_EQ(regen[322 * 600 + 340], lv_color_to_u16(lv_color_hex(0x5CBD68)));
    CHECK_EQ(regen[322 * 600 + 260], lv_color_to_u16(lv_color_hex(0x2B3236)));
    clock = 100;
    fixture.display->process();
    fixture.display->refresh();
    CHECK(fixture.pixels() != regen); // Moving lanes retain the current speed.
    const auto parked = render(-500, "P"); // Park suppresses even a nonzero stale power value.
    for (int y = 0; y < 140; ++y)
        for (int x = 500; x < 600; ++x)
            CHECK_EQ(parked[y * 600 + x], 0); // The speed-limit sign is hidden too.
    for (int y = 318; y < 327; ++y)
        for (int x = 150; x < 450; ++x)
            CHECK_EQ(parked[y * 600 + x], 0);
    for (int y = 30; y < 140; ++y)
        for (int x = 15; x < 200; ++x)
            CHECK_EQ(parked[y * 600 + x], 0);
    clock = 300;
    fixture.display->process();
    fixture.display->refresh();
    CHECK(fixture.pixels() == parked);
    fixture.display->set_projection_mirrored(true);
    const auto mirrored = fixture.pixels();
    for (int y = 0; y < 450; ++y)
        for (int x = 0; x < 600; ++x)
            CHECK_EQ(mirrored[y * 600 + x], parked[y * 600 + 599 - x]);
    fixture.display->set_projection_mirrored(false);
    const auto reversing = render(-500, "R");
    CHECK_EQ(reversing[322 * 600 + 340], lv_color_to_u16(lv_color_hex(0x5CBD68)));
    bool speed_visible = false;
    for (int y = 30; y < 140; ++y)
        for (int x = 15; x < 200; ++x)
            speed_visible = speed_visible || reversing[y * 600 + x] != 0;
    CHECK(speed_visible);
}

TEST_CASE("Perspective reversing moves lane markings back by the travelled distance") {
    using namespace tesla_headup;
    Fixture fixture;
    static std::uint32_t clock = 0;
    clock = 0;
    lv_tick_set_cb([] { return clock; });
    auto& canvas = fixture.display->canvas();
    CHECK(canvas.select_layout(platform::DashboardLayout::Perspective));
    const auto render = [&](std::string_view gear) {
        canvas.begin_frame();
        canvas.draw_text({.text="75", .role=application::TextRole::PrimaryValue});
        canvas.draw_text({.text="km/h", .role=application::TextRole::Unit});
        canvas.draw_text({.text=gear, .role=application::TextRole::Gear});
        canvas.end_frame();
        fixture.display->refresh();
    };
    render("D");
    const auto start = fixture.pixels();
    clock = 100;
    fixture.display->process();
    fixture.display->refresh();
    CHECK(fixture.pixels() != start);
    render("R");
    clock = 200;
    fixture.display->process();
    fixture.display->refresh();
    const auto reversed = fixture.pixels();
    // Road pixels return to their initial phase; the footer now says R.
    // Exclude the scaled car: clipped alpha blending can round its edge pixels
    // differently between a full initial frame and a narrow lane repaint.
    for (int y = 0; y < 301; ++y)
        for (int x = 0; x < 600; ++x)
            if (!(x >= 267 && x <= 333 && y >= 175 && y <= 257))
                CHECK_EQ(start[y * 600 + x], reversed[y * 600 + x]);
}

TEST_CASE("Both HUDs render CAN NONE as a striped sign and hide only unknown") {
    using namespace tesla_headup;
    for (const bool road : {false, true}) {
        PreviewOptions options;
        options.preview_perspective = road;
        Fixture fixture{options};
        application::TelemetryStore telemetry;
        application::SpeedLimitIndicator feature;
        application::Dashboard dashboard{fixture.display->canvas()};
        CHECK(dashboard.add_feature(feature, false));
        application::DashboardRenderScheduler scheduler{dashboard};
        application::SpeedLimitPresenter presenter{telemetry, feature, dashboard, scheduler};
        dashkit::DashKitTelemetryIngestor ingestor{telemetry};
        unsigned step = 0;
        // Interleave known limits with NONE, including every possible upper
        // flag combination. Each NONE replaces the number with stripes.
        for (const auto packed : {10,31,26,63,30,95,16,127,10,159,26,191,30,223,16,255,26,0}) {
            const auto now = std::chrono::milliseconds{100 * step++};
            const std::array<std::uint8_t, 19> packet{
                1, 1,0,0,0, 0, 0x99,0x03,0,0, 8,
                0,static_cast<std::uint8_t>(packed),0,0,0,0,0,0};
            CHECK(ingestor.ingest(packet, now).accepted_packet());
            CHECK(presenter.refresh(now));
            CHECK(scheduler.tick(now));
            fixture.display->refresh();
            const auto raw = packed & 31;
            const bool numeric = raw != 0 && raw != 31;
            CHECK_EQ(dashboard.is_enabled(application::FeatureId::SpeedLimit), raw != 0);
            if (raw != 0) CHECK_EQ(feature.speed_limit().is_unrestricted(), raw == 31);
            if (numeric) CHECK_EQ(feature.speed_limit().display_value(), raw * 5);
            const auto pixels = fixture.pixels();
            unsigned red = 0;
            for (int y = 0; y < 260; ++y)
                for (int x = 480; x < 600; ++x)
                    red += pixels[y * 600 + x] == lv_color_to_u16(lv_color_hex(0xE02020));
            if (numeric) CHECK(red > 500);
            else CHECK_EQ(red, 0U);
            unsigned white = 0;
            for (int y = 0; y < 260; ++y)
                for (int x = 480; x < 600; ++x)
                    white += pixels[y * 600 + x] == 0xFFFF;
            if (raw == 31) CHECK(white > 1500);
            if (raw == 0) CHECK_EQ(white, 0U);
            if (raw == 31) {
                int left = 600, right = 0, top = 450, bottom = 0;
                for (int y = 0; y < 260; ++y) for (int x = 480; x < 600; ++x) {
                    if (pixels[y * 600 + x] != 0xFFFF) continue;
                    left = std::min(left, x); right = std::max(right, x);
                    top = std::min(top, y); bottom = std::max(bottom, y);
                }
                const int cx = (left + right) / 2, cy = (top + bottom) / 2;
                unsigned stripes = 0;
                bool previous_dark = false;
                // Restrict the scan to the stripe band, excluding the inset ring.
                for (int x = cx - 23; x <= cx + 23; ++x) {
                    const bool dark = pixels[cy * 600 + x] == lv_color_to_u16(lv_color_hex(0x202020));
                    if (dark && !previous_dark) ++stripes;
                    previous_dark = dark;
                }
                CHECK_EQ(stripes, 5U);
            }
        }
    }
}

TEST_CASE("Perspective centers Autopilot above the speed unit as digit widths change") {
    using namespace tesla_headup;
    Fixture fixture;
    CHECK(fixture.display->canvas().select_layout(platform::DashboardLayout::Perspective));
    for (const auto speed : {"0", "75", "130", "400"}) {
        draw(*fixture.display, speed);
        const auto find = [&](auto&& self, lv_obj_t* object, bool badge) -> lv_obj_t* {
            if (badge && lv_obj_check_type(object, &lv_image_class) &&
                lv_image_get_src(object) == &platform::assets::autopilot_perspective_image)
                return object;
            if (!badge && lv_obj_check_type(object, &lv_label_class) &&
                std::string_view{lv_label_get_text(object)} == "km/h")
                return object;
            for (unsigned i = 0; i < lv_obj_get_child_count(object); ++i)
                if (auto* found = self(self, lv_obj_get_child(object, i), badge)) return found;
            return nullptr;
        };
        auto* screen = lv_display_get_screen_active(lv_display_get_default());
        auto* value = find(find, screen, false);
        auto* badge = find(find, screen, true);
        CHECK(value && badge);
        CHECK_EQ(lv_obj_get_parent(value), lv_obj_get_parent(badge));
        CHECK(std::abs(2 * lv_obj_get_x(value) + lv_obj_get_width(value) -
                       2 * lv_obj_get_x(badge) - lv_obj_get_width(badge)) <= 1);
        CHECK(lv_obj_get_y(badge) >= 18);
        CHECK(lv_obj_get_y(badge) + lv_obj_get_height(badge) < lv_obj_get_y(value));
    }
}

TEST_CASE("Waveshare road motion flushes lane regions instead of the whole panel") {
    using namespace tesla_headup;
    Fixture fixture{parse({"simulator", "--waveshare"})};
    auto& canvas = fixture.display->canvas();
    CHECK(canvas.select_layout(platform::DashboardLayout::Perspective));
    static std::uint32_t clock = 0;
    clock = 0;
    lv_tick_set_cb([] { return clock; });
    draw(*fixture.display, "130");
    struct FlushStats { unsigned bytes{0}; } stats;
    auto* display = lv_display_get_default();
    lv_display_set_driver_data(display, &stats);
    lv_display_set_flush_cb(display, [](lv_display_t* d, const lv_area_t* area, std::uint8_t*) {
        auto* measured = static_cast<FlushStats*>(lv_display_get_driver_data(d));
        measured->bytes += (area->x2 - area->x1 + 1) * (area->y2 - area->y1 + 1) * 2;
        lv_display_flush_ready(d);
    });
    for (const unsigned time : {100U, 200U, 300U, 400U, 500U}) {
        stats.bytes = 0;
        clock = time;
        fixture.display->process();
        fixture.display->refresh();
        CHECK(stats.bytes > 0);
        CHECK(stats.bytes < 100'000U); // Full-panel fallback would send 540,000.
    }
    stats.bytes = 0;
    draw(*fixture.display, "131");
    CHECK(stats.bytes < 250'000U); // A telemetry update must not trigger that fallback either.
    stats.bytes = 0;
    draw(*fixture.display, "131");
    CHECK_EQ(stats.bytes, 0U); // Identical telemetry must leave retained widgets alone.
    stats.bytes = 0;
    canvas.begin_frame();
    canvas.end_frame();
    fixture.display->refresh();
    CHECK(stats.bytes > 0); // Missing outputs must still clear the previous visible state.
}

TEST_CASE("Moving road dashes reveal a fixed lane silhouette at every phase") {
    using namespace tesla_headup;
    Fixture fixture;
    CHECK(fixture.display->canvas().select_layout(platform::DashboardLayout::Perspective));
    static std::uint32_t clock = 0;
    clock = 0;
    lv_tick_set_cb([] { return clock; });
    draw(*fixture.display, "130");
    std::array<std::vector<std::uint16_t>, 450> opaque_rows;
    unsigned comparisons = 0;
    for (unsigned time = 0; time < 600; time += 20) {
        clock = time;
        fixture.display->process();
        fixture.display->refresh();
        const auto pixels = fixture.pixels();
        for (int y = 160; y < 276; ++y) {
            if (y >= 170 && y < 260) continue; // Exclude the shifted ego sprite.
            const auto first = pixels.begin() + y * 600 + 225;
            const auto last = first + 53;
            // Full-opacity rows have identical color and must have identical
            // geometry; feathered dash endpoints intentionally change alpha.
            if (*std::max_element(first, last) != 0x039F) continue;
            if (opaque_rows[y].empty()) opaque_rows[y].assign(first, last);
            else {
                CHECK(std::equal(first, last, opaque_rows[y].begin()));
                ++comparisons;
            }
        }
    }
    CHECK(comparisons > 50);
}

TEST_CASE("Both HUDs orbit every four minutes with black edges through optical correction") {
    using namespace tesla_headup;
    constexpr std::array<std::array<int, 2>, 8> positions{{
        {1,1}, {0,2}, {-1,1}, {-2,0}, {-1,-1}, {0,-2}, {1,-1}, {2,0}}};
    for (const bool road : {false, true}) for (const bool corrected : {false, true}) {
        PreviewOptions options;
        options.preview_perspective = road;
        options.optical_correction = corrected;
        Fixture fixture{options};
        static std::uint32_t clock = 0;
        clock = 0;
        lv_tick_set_cb([] { return clock; });
        // Recreate the layout under the deterministic clock. SDL's real tick
        // was in use when the fixture first created its timers.
        CHECK(fixture.display->canvas().select_layout(road ? platform::DashboardLayout::Minimalistic
                                                           : platform::DashboardLayout::Perspective));
        CHECK(fixture.display->canvas().select_layout(road ? platform::DashboardLayout::Perspective
                                                           : platform::DashboardLayout::Minimalistic));
        draw(*fixture.display, "0"); // Stationary scene isolates the orbit timer.
        auto* content = lv_obj_get_child(lv_display_get_screen_active(lv_display_get_default()), 0);
        CHECK_EQ(lv_obj_get_x(content), 0);
        CHECK_EQ(lv_obj_get_y(content), 0);
        clock = platform::LvglPixelOrbit::interval_ms - 1;
        fixture.display->process();
        CHECK_EQ(lv_obj_get_x(content), 0);
        CHECK_EQ(lv_obj_get_y(content), 0);
        auto previous = fixture.pixels();
        for (unsigned step = 0; step < 16; ++step) {
            clock = (step + 1) * platform::LvglPixelOrbit::interval_ms;
            fixture.display->process();
            fixture.display->refresh();
            CHECK_EQ(lv_obj_get_x(content), positions[step % 8][0]);
            CHECK_EQ(lv_obj_get_y(content), positions[step % 8][1]);
            const auto pixels = fixture.pixels();
            CHECK(pixels != previous);
            for (int y = 0; y < 450; ++y) {
                CHECK_EQ(pixels[y * 600], 0);
                CHECK_EQ(pixels[y * 600 + 599], 0);
            }
            previous = pixels;
        }
    }
}

TEST_CASE("Both HUDs retain unchanged complete telemetry and clear missing outputs") {
    using namespace tesla_headup;
    for (const bool road : {false, true}) {
        PreviewOptions options;
        options.preview_perspective = road;
        Fixture fixture{options};
        auto& canvas = fixture.display->canvas();
        const auto render = [&](bool complete) {
            using namespace application;
            canvas.begin_frame();
            if (complete) {
                canvas.draw_text({.text="75", .role=TextRole::PrimaryValue});
                canvas.draw_text({.text="km/h", .role=TextRole::Unit});
                canvas.draw_text({.text="50", .role=TextRole::SpeedLimit});
                canvas.draw_text({.text="D", .role=TextRole::Gear});
                canvas.draw_power({.permille=500});
                canvas.draw_battery({.percent=51});
                canvas.draw_symbol({.symbol=Symbol::LeftArrow, .role=SymbolRole::TurnSignal,
                                    .visible=true, .illuminated=false});
                canvas.draw_symbol({.symbol=Symbol::Autopilot, .role=SymbolRole::Autopilot,
                                    .visible=true, .illuminated=true});
                canvas.draw_edge_gradient({.edge=DisplayEdge::Left});
                canvas.draw_edge_gradient({.edge=DisplayEdge::Right});
            }
            canvas.end_frame();
            fixture.display->refresh();
        };
        render(true);
        unsigned bytes = 0;
        auto* display = lv_display_get_default();
        lv_display_set_driver_data(display, &bytes);
        lv_display_set_flush_cb(display, [](lv_display_t* d, const lv_area_t* a, std::uint8_t*) {
            *static_cast<unsigned*>(lv_display_get_driver_data(d)) +=
                (a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1) * 2;
            lv_display_flush_ready(d);
        });
        for (unsigned cycle = 0; cycle < 2; ++cycle) {
            bytes = 0;
            render(true);
            CHECK_EQ(bytes, 0U);
            render(false);
            CHECK(bytes > 0);
            bytes = 0;
            render(true);
            CHECK(bytes > 0);
        }
    }
}

TEST_CASE("Both HUD backgrounds use exact RGB565 zero in direct and mirrored output") {
    for (const bool road : {false, true}) {
        PreviewOptions options;
        options.preview_perspective = road;
        Fixture fixture{options};
        draw(*fixture.display, "75");
        for (const bool mirrored : {false, true}) {
            fixture.display->set_projection_mirrored(mirrored);
            const auto pixels = fixture.pixels();
            for (int y = 0; y < 450; ++y)
                for (int x = 0; x < 600; ++x)
                    if (x < 10 || x >= 590 || y < 10 || y >= 440)
                        CHECK_EQ(pixels[y * 600 + x], 0U);
        }
    }
}

TEST_CASE("Optical calibration grid covers the full panel and mirrors at the output boundary") {
    const auto options = parse({"simulator", "--calibration-grid"});
    CHECK(options.calibration_grid);
    Fixture fixture{options};
    fixture.display->refresh();
    const auto direct = fixture.pixels();
    CHECK_EQ(direct[0], 0U);
    CHECK_EQ(direct[5 * 600 + 5], 0xFFFFU);
    CHECK_EQ(direct[444 * 600 + 594], 0xFFFFU);
    for (int row = 0; row < 6; ++row)
        for (int column = 0; column < 8; ++column)
            CHECK_EQ(direct[(25 + 80 * row) * 600 + 20 + 80 * column],
                     lv_color_to_u16(lv_color_hex(0x00FF80)));
    CHECK_EQ(direct[225 * 600 + 300], lv_color_to_u16(lv_color_hex(0x00CFFF)));
    fixture.display->set_projection_mirrored(true);
    const auto mirrored = fixture.pixels();
    for (int y = 0; y < 450; ++y)
        for (int x = 0; x < 600; ++x)
            CHECK_EQ(mirrored[y * 600 + x], direct[y * 600 + 599 - x]);
}

TEST_CASE("Corrected optical grid is opt-in and mirrored only after remapping") {
    PreviewOptions options;
    options.calibration_grid = true;
    options.optical_correction = true;
    Fixture fixture{options};
    fixture.display->refresh();
    const auto direct = fixture.pixels();
    fixture.display->set_projection_mirrored(true);
    const auto mirrored = fixture.pixels();
    for (int y = 0; y < 450; ++y)
        for (int x = 0; x < 600; ++x)
            CHECK_EQ(mirrored[y*600+x],direct[y*600+599-x]);
    CHECK(!parse({"simulator"}).optical_correction);
    CHECK(parse({"simulator","--optical-correction"}).optical_correction);
}

TEST_CASE("simulator preview speeds preserve defaults and reject malformed or out of range input") {
    CHECK_EQ(parse({"simulator"}).preview_speed, 135);
    CHECK_EQ(parse({"simulator"}).preview_speed_limit, 50);
    CHECK(parse({"simulator", "--preview-no-speed-limit"}).preview_no_speed_limit);
    const auto options = parse({"simulator", "--preview-speed", "130", "--preview-speed-limit", "130"});
    CHECK(options.error.empty());
    CHECK_EQ(options.preview_speed, 130);
    CHECK_EQ(options.preview_speed_limit, 130);
    CHECK(parse({"simulator", "--preview-speed", "0"}).error.empty());
    CHECK(parse({"simulator", "--preview-speed", "400"}).error.empty());
    for (const auto flag : {"--preview-speed", "--preview-speed-limit"}) {
        CHECK(!parse({"simulator", flag}).error.empty());
        for (const auto value : {"-1", "abc", "1.5", "1x", "9999999999999999999"})
            CHECK(!parse({"simulator", flag, value}).error.empty());
    }
    CHECK(!parse({"simulator", "--preview-speed", "401"}).error.empty());
    CHECK(!parse({"simulator", "--preview-speed-limit", "0"}).error.empty());
    CHECK(!parse({"simulator", "--preview-speed-limit", "151"}).error.empty());
}
} // namespace
