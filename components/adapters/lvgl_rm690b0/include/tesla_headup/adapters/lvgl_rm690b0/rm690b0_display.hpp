#pragma once

#include "tesla_headup/adapters/lvgl_dashboard/lvgl_dashboard_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/vertical_optical_warp.hpp"
#include "esp_err.h"
#include "lvgl.h"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace tesla_headup::platform {

// Waveshare ESP32-S3-Touch-AMOLED-2.41, 600x450 landscape.
class Rm690b0Display final {
public:
    static constexpr int logical_width = 600;
    static constexpr int logical_height = 450;

    [[nodiscard]] esp_err_t initialize() noexcept;
    [[nodiscard]] esp_err_t set_optical_correction(bool enabled) noexcept;
    void process() noexcept;
    void set_projection_mirrored(bool mirrored) noexcept;
    [[nodiscard]] bool projection_mirrored() const noexcept { return mirrored_; }
    [[nodiscard]] esp_err_t set_brightness_percent(std::uint8_t percent) noexcept;
    [[nodiscard]] std::uint8_t brightness_percent() const noexcept { return brightness_; }
    [[nodiscard]] bool ready() const noexcept { return display_ != nullptr && canvas_.ready(); }
    [[nodiscard]] LvglDashboardCanvas& canvas() noexcept { return canvas_; }

private:
    static void flush(lv_display_t* display, const lv_area_t* area, std::uint8_t* pixels);
    static void round_area(lv_event_t* event);
    [[nodiscard]] esp_err_t command(std::uint8_t cmd, const void* data = nullptr,
                                    std::size_t size = 0) noexcept;
    [[nodiscard]] esp_err_t reset_panel() noexcept;
    [[nodiscard]] esp_err_t write_pixels(const lv_area_t& area, std::uint8_t* pixels) noexcept;
    void transmit_area(const lv_area_t& area, std::uint8_t* pixels) noexcept;
    void poll_touch() noexcept;

    void* spi_{nullptr};
    void* i2c_bus_{nullptr};
    void* touch_device_{nullptr};
    std::uint32_t last_touch_poll_{0};
    std::uint32_t performance_window_{0};
    std::uint32_t frame_count_{0};
    std::uint64_t render_microseconds_{0};
    std::uint64_t transfer_microseconds_{0};
    std::uint64_t transferred_bytes_{0};
    lv_display_t* display_{nullptr};
    void* buffer_{nullptr};
    bool optical_correction_requested_{false};
    std::uint16_t* optical_frame_{nullptr};
    std::unique_ptr<VerticalOpticalWarp> optical_warp_;
    OpticalDirtyRegions optical_dirty_;
    LvglDashboardCanvas canvas_{};
    bool mirrored_{true};
    std::uint8_t brightness_{100};
};

}  // namespace tesla_headup::platform
