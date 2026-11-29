#pragma once
#include "tesla_headup/adapters/lvgl_dashboard/lvgl_dashboard_canvas.hpp"
#include "preview_options.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/vertical_optical_warp.hpp"
#include <SDL.h>
#include <lvgl.h>
#include <array>
#include <cstdint>
#include <vector>
#include <memory>
namespace tesla_headup::simulator {
class LvglSdlDisplay final {
public:
    static constexpr int width = 600;
    static constexpr int height = 450;
    explicit LvglSdlDisplay(SDL_Renderer& renderer, PreviewOptions options = {});
    ~LvglSdlDisplay();
    LvglSdlDisplay(const LvglSdlDisplay&) = delete;
    LvglSdlDisplay& operator=(const LvglSdlDisplay&) = delete;
    [[nodiscard]] bool ready() const noexcept;
    [[nodiscard]] platform::LvglDashboardCanvas& canvas() noexcept { return canvas_; }
    void set_projection_mirrored(bool mirrored) noexcept;
    [[nodiscard]] bool projection_mirrored() const noexcept { return projection_mirrored_; }
    [[nodiscard]] bool save_screenshot(const char* path) noexcept;
    void refresh() noexcept;
    void process() noexcept;
private:
    static void flush(lv_display_t*, const lv_area_t*, std::uint8_t*) noexcept;
    void receive(const lv_area_t&, const std::uint8_t*) noexcept;
    void present() noexcept;
    SDL_Renderer& renderer_;
    SDL_Texture* texture_{nullptr};
    lv_display_t* display_{nullptr};
    platform::LvglDashboardCanvas canvas_{};
    std::array<std::uint16_t, width * 20> draw_buffer_{};
    std::vector<std::uint16_t> panel_ram_;
    std::vector<std::uint16_t> presented_frame_;
    std::unique_ptr<platform::VerticalOpticalWarp> optical_warp_;
    bool projection_mirrored_{true};
    bool frame_dirty_{false};
};
}  // namespace tesla_headup::simulator
