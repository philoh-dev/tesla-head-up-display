#pragma once

#include "tesla_headup/application/telemetry/telemetry_store.hpp"

namespace tesla_headup::application {

// DashPilot's 90-second driving loop, sampled at 10 Hz through the normal
// telemetry store. No BLE connection or CAN transmission is involved.
class DashPilotDemoSource final {
public:
    explicit DashPilotDemoSource(TelemetryStore& telemetry) noexcept : telemetry_(telemetry) {}
    [[nodiscard]] bool tick(TelemetryTime now) noexcept;

private:
    TelemetryStore& telemetry_;
    std::optional<TelemetryTime> started_at_{};
    std::optional<TelemetryTime> last_update_at_{};
};

}  // namespace tesla_headup::application
