#include "test.hpp"
#include "lvgl_sdl_display.hpp"
#include "tesla_headup/application/dashboard/dashboard.hpp"
#include "tesla_headup/application/dashboard/centered_vehicle_speed.hpp"
#include "tesla_headup/application/dashboard/speed_limit_indicator.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/indicator_images.hpp"

#include <algorithm>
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
        if (expect_ready && !options.preview_road_scene)
            (void)display->canvas().select_layout(tesla_headup::platform::DashboardLayout::TrueHud);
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
    CHECK(canvas.select_layout(platform::DashboardLayout::TrueHud) ||
          canvas.layout() == platform::DashboardLayout::TrueHud);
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
        CHECK_EQ(canvas.layout(), platform::DashboardLayout::RoadScene);
        CHECK(canvas.take_layout_changed());
        CHECK(!canvas.take_layout_changed());
        dashboard.render();
        fixture.display->refresh();
        const auto road = fixture.pixels();
        CHECK(road != initial);
        CHECK_EQ(road[50 * 600 + 300], 0U); // Black stage background.
        CHECK(std::count(road.begin(), road.end(),
            lv_color_to_u16(lv_color_hex(0xE02020))) > 100); // Red speed-limit ring.
        CHECK(platform::assets::road_scene_vehicle_image.data != nullptr);
        CHECK_EQ(lv_obj_get_child_count(screen), 1U);
        CHECK(!canvas.touch(1, 100, 200, now + 300));
        CHECK(!canvas.touch(1, 400, 210, now + 400));
        CHECK(canvas.touch(0, 400, 210, now + 500));
        CHECK_EQ(canvas.layout(), platform::DashboardLayout::TrueHud);
        dashboard.render();
        fixture.display->refresh();
        CHECK(fixture.pixels() == initial); // Same telemetry after every switch.
        CHECK(platform::assets::road_scene_vehicle_image.data == nullptr);
        CHECK_EQ(lv_obj_get_child_count(screen), 1U);
    }
}

TEST_CASE("Juniper Road Scene keeps a red sign with assist and separates footer power from its badge") {
    using namespace tesla_headup;
    Fixture fixture{parse({"simulator", "--waveshare"})};
    auto& canvas = fixture.display->canvas();
    CHECK(canvas.select_layout(platform::DashboardLayout::RoadScene));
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
    for (int y = 95; y < 339; ++y) {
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
    CHECK_EQ(positive[401 * 600 + 260], lv_color_to_u16(lv_color_hex(0xB8C1C5)));
    unsigned bar_width = 0;
    for (int x = 0; x < 600; ++x)
        if (positive[400 * 600 + x] != 0) ++bar_width;
    CHECK_EQ(bar_width, 300U);
    unsigned bar_height = 0;
    for (int y = 390; y < 405; ++y)
        if (positive[y * 600 + 200] == lv_color_to_u16(lv_color_hex(0x2B3236))) ++bar_height;
    CHECK_EQ(bar_height, 9U);
    CHECK(std::all_of(positive.begin() + 405 * 600, positive.end(),
        [](auto pixel) { return pixel == 0; })); // Former top spacer is now below the footer.
    const auto regen = render(-500, "D");
    CHECK_EQ(regen[401 * 600 + 340], lv_color_to_u16(lv_color_hex(0x5CBD68)));
    CHECK_EQ(regen[401 * 600 + 260], lv_color_to_u16(lv_color_hex(0x2B3236)));
    clock = 100;
    fixture.display->process();
    fixture.display->refresh();
    CHECK(fixture.pixels() != regen); // Moving lanes retain the current speed.
    const auto parked = render(0, "P");
    clock = 300;
    fixture.display->process();
    fixture.display->refresh();
    CHECK(fixture.pixels() == parked);
    fixture.display->set_projection_mirrored(true);
    const auto mirrored = fixture.pixels();
    for (int y = 0; y < 450; ++y)
        for (int x = 0; x < 600; ++x)
            CHECK_EQ(mirrored[y * 600 + x], parked[y * 600 + 599 - x]);
}

TEST_CASE("Road Scene reversing moves lane markings back by the travelled distance") {
    using namespace tesla_headup;
    Fixture fixture;
    static std::uint32_t clock = 0;
    clock = 0;
    lv_tick_set_cb([] { return clock; });
    auto& canvas = fixture.display->canvas();
    CHECK(canvas.select_layout(platform::DashboardLayout::RoadScene));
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
    for (int y = 0; y < 351; ++y)
        for (int x = 0; x < 600; ++x)
            if (!(x >= 267 && x <= 333 && y >= 187 && y <= 268))
                CHECK_EQ(start[y * 600 + x], reversed[y * 600 + x]);
}

TEST_CASE("Waveshare road motion flushes lane regions instead of the whole panel") {
    using namespace tesla_headup;
    Fixture fixture{parse({"simulator", "--waveshare"})};
    auto& canvas = fixture.display->canvas();
    CHECK(canvas.select_layout(platform::DashboardLayout::RoadScene));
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

TEST_CASE("Both HUDs retain unchanged complete telemetry and clear missing outputs") {
    using namespace tesla_headup;
    for (const bool road : {false, true}) {
        PreviewOptions options;
        options.preview_road_scene = road;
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
        options.preview_road_scene = road;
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

TEST_CASE("simulator preview speeds preserve defaults and reject malformed or out of range input") {
    CHECK_EQ(parse({"simulator"}).preview_speed, 135);
    CHECK_EQ(parse({"simulator"}).preview_speed_limit, 50);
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
