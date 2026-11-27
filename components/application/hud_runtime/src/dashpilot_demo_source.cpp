// Adapted from DashPilot DemoDataSource.swift / DemoDataSource.kt.
// Copyright (c) 2026 Softwired Technologies Ltd. MIT; see licenses/DashPilot-MIT.txt.
// Extended locally with Park and a low-speed reversing manoeuvre.
#include "tesla_headup/application/hud_runtime/dashpilot_demo_source.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace tesla_headup::application {
namespace {
double cruise(double seconds) noexcept { return 70 + 20 * std::sin(seconds * 0.02); }
}

bool DashPilotDemoSource::tick(TelemetryTime now) noexcept {
    using namespace std::chrono_literals;
    if (last_update_at_ && now < *last_update_at_) return false;
    if (!started_at_) started_at_ = now;
    if (last_update_at_ && now >= *last_update_at_ && now - *last_update_at_ < 100ms)
        return false;

    const auto elapsed = now - *started_at_;
    const double t = elapsed.count() / 1000.0;
    const auto lap = static_cast<std::uint64_t>(elapsed.count() / 90'000);
    const double phase = std::fmod(t, 90.0);
    double speed = cruise(t);
    const bool turning = phase >= 25 && phase < 33;
    const bool braking = phase >= 50 && phase < 68;
    const bool parked = phase >= 68 && phase < 72;
    const bool reversing = phase >= 72 && phase < 78;
    if (turning) {
        speed *= 1 - 0.5 * std::sin((phase - 25) / 8 * std::numbers::pi);
    } else if (braking) {
        speed = cruise(t - (phase - 50)) * (1 - (phase - 50) / 18);
    } else if (parked) {
        speed = 0;
    } else if (reversing) {
        // Speed remains an unsigned magnitude; Reverse selects lane direction.
        speed = 6 * std::sin((phase - 72) / 6 * std::numbers::pi);
    } else if (phase >= 78) {
        speed *= (phase - 78) / 12;
    }

    const auto timestamp = static_cast<std::uint32_t>(now.count());
    constexpr std::array<std::uint16_t, 3> limits{50, 90, 130};
    (void)telemetry_.update_vehicle_speed(*domain::VehicleSpeed::from_kilometres_per_hour(
        static_cast<std::uint16_t>(std::lround(speed))), timestamp, now);
    (void)telemetry_.update_selected_gear(parked ? domain::SelectedGear::Park :
        reversing ? domain::SelectedGear::Reverse : domain::SelectedGear::Drive, timestamp, now);
    (void)telemetry_.update_speed_limit(
        *domain::SpeedLimit::from_display_value(limits[lap % limits.size()]), timestamp, now);
    (void)telemetry_.update_autopilot_state(parked || reversing ? domain::AutopilotState::Disabled :
        domain::AutopilotState::ActiveNominal, timestamp, now);
    const bool blink = std::fmod(t, 1.0) < 0.5;
    (void)telemetry_.update_turn_signal_lamp(
        TurnSignalLampSide::Left, turning && lap % 2 == 0 && blink, timestamp, now);
    (void)telemetry_.update_turn_signal_lamp(
        TurnSignalLampSide::Right, turning && lap % 2 != 0 && blink, timestamp, now);
    (void)telemetry_.update_blind_spot(BlindSpotSide::Left, std::fmod(t, 23.0) < 3, timestamp, now);
    (void)telemetry_.update_blind_spot(BlindSpotSide::Right, std::fmod(t, 29.0) < 3, timestamp, now);

    (void)telemetry_.update_battery_power_limits({30'000, 6'000}, timestamp, now);
    (void)telemetry_.update_battery_energy(domain::BatteryEnergy{7'500,
        static_cast<std::uint32_t>(std::lround(std::max(1'000.0, 6'000 - t)))}, timestamp, now);
    (void)telemetry_.update_battery_buffer(150, timestamp, now);
    (void)telemetry_.update_battery_electrical(domain::BatteryElectricalState{
        static_cast<std::uint16_t>(std::lround((380 + std::sin(t * 0.2) * 5) * 100)),
        static_cast<std::int16_t>(std::lround(speed * (braking ? -12 : 4)))}, timestamp, now);
    last_update_at_ = now;
    return true;
}

}  // namespace tesla_headup::application
