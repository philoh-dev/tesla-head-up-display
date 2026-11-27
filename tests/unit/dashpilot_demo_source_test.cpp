#include "test.hpp"
#include "tesla_headup/application/hud_runtime/dashpilot_demo_source.hpp"

#include <array>
#include <cmath>

using namespace std::chrono_literals;
using namespace tesla_headup;

TEST_CASE("DashPilot demo starts relative to boot and publishes at 10Hz") {
    application::TelemetryStore telemetry;
    application::DashPilotDemoSource demo{telemetry};
    CHECK(demo.tick(5s));
    CHECK_EQ(telemetry.vehicle_speed(5s).current_value->kilometres_per_hour(), 70);
    CHECK_EQ(telemetry.selected_gear(5s).current_value, domain::SelectedGear::Drive);
    CHECK_EQ(telemetry.battery_charge(5s)->percent(), 79);
    CHECK_EQ(telemetry.power_flow(5s)->permille(), 35);
    CHECK(!demo.tick(5'099ms));
    CHECK(demo.tick(5'100ms));
    CHECK(!demo.tick(4s)); // Do not replace newer telemetry with older samples.
    CHECK(demo.tick(5'200ms));
}

TEST_CASE("DashPilot driving loop stays continuous fresh and repeats limits across three laps") {
    application::TelemetryStore telemetry;
    application::DashPilotDemoSource demo{telemetry};
    int previous = 70;
    constexpr std::array<unsigned, 3> limits{50, 90, 130};
    for (auto time = 0ms; time <= 270s; time += 100ms) {
        CHECK(demo.tick(time));
        const auto speed = telemetry.vehicle_speed(time);
        CHECK(speed.fresh());
        const int value = speed.current_value->kilometres_per_hour();
        CHECK(std::abs(value - previous) <= 2);
        previous = value;
        CHECK_EQ(telemetry.speed_limit(time).current_value->display_value(),
                 limits[(time.count() / 90'000) % 3]);
        CHECK(telemetry.power_flow(time).has_value());
        CHECK(telemetry.battery_charge(time).has_value());
        if (time == 29s) CHECK_EQ(value, 40);
        if (time == 59s) {
            CHECK_EQ(value, 43);
            CHECK(telemetry.power_flow(time)->permille() < 0);
        }
        const auto phase = time.count() % 90'000;
        if (phase >= 68'000 && phase < 72'000) {
            CHECK_EQ(value, 0);
            CHECK_EQ(telemetry.selected_gear(time).current_value, domain::SelectedGear::Park);
            CHECK(!telemetry.autopilot(time).active());
        } else if (phase >= 72'000 && phase < 78'000) {
            CHECK(value <= 6);
            CHECK_EQ(telemetry.selected_gear(time).current_value, domain::SelectedGear::Reverse);
            CHECK(!telemetry.autopilot(time).active());
        } else CHECK_EQ(telemetry.selected_gear(time).current_value, domain::SelectedGear::Drive);
        if (time == 75s) CHECK_EQ(value, 6);
        if (time == 78s) CHECK_EQ(value, 0);
        if (time == 90s) CHECK_EQ(value, 89);
    }
    CHECK(!telemetry.vehicle_speed(271s).fresh()); // Existing fallback expires demo data too.
}

TEST_CASE("DashPilot demo alternates turns and preserves blind-spot and blink cadence") {
    application::TelemetryStore telemetry;
    application::DashPilotDemoSource demo{telemetry};
    for (auto time = 0ms; time <= 118s; time += 100ms) {
        CHECK(demo.tick(time));
        if (time == 0ms) {
            CHECK(telemetry.blind_spots(time).current_value.left_occupied());
            CHECK(telemetry.blind_spots(time).current_value.right_occupied());
        }
        if (time == 25s) {
            CHECK(telemetry.turn_signals(time).signals.left_active());
            CHECK(telemetry.turn_signals(time).illuminated);
            CHECK(telemetry.blind_spots(time).current_value.left_occupied());
        }
        if (time == 25'500ms) {
            CHECK(telemetry.turn_signals(time).signals.left_active());
            CHECK(!telemetry.turn_signals(time).illuminated);
        }
        if (time == 115s) CHECK(telemetry.turn_signals(time).signals.right_active());
        if (time == 116s) CHECK(telemetry.blind_spots(time).current_value.right_occupied());
    }
}
