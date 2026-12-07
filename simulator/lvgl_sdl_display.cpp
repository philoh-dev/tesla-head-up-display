#include "lvgl_sdl_display.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/optical_calibration.hpp"
#include <algorithm>
namespace tesla_headup::simulator {
LvglSdlDisplay::LvglSdlDisplay(SDL_Renderer& renderer, PreviewOptions options)
    : renderer_(renderer), panel_ram_(width * height), presented_frame_(width * height) {
    lv_init();
    lv_tick_set_cb([] { return SDL_GetTicks(); });
    if (!options.error.empty()) return;
    if (options.optical_correction)
        optical_warp_ = std::make_unique<platform::VerticalOpticalWarp>(platform::bench_optical_profile, platform::housing_top_width);
    (void)SDL_RenderSetLogicalSize(&renderer_, width, height);
    texture_ = SDL_CreateTexture(&renderer_, SDL_PIXELFORMAT_RGB565,
                                SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!texture_) return;
    display_ = lv_display_create(width, height);
    if (!display_) return;
    lv_timer_set_period(lv_display_get_refr_timer(display_), 20);
    lv_display_set_color_format(display_, LV_COLOR_FORMAT_RGB565);
    lv_display_set_user_data(display_, this);
    lv_display_set_flush_cb(display_, flush);
    lv_display_set_buffers(display_, draw_buffer_.data(), nullptr, sizeof(draw_buffer_), LV_DISPLAY_RENDER_MODE_PARTIAL);
    if (!canvas_.initialize(*display_)) { lv_display_delete(display_); display_ = nullptr; }
    else if (options.preview_perspective) (void)canvas_.select_layout(platform::DashboardLayout::Perspective);
    else if (options.preview_minimalistic) (void)canvas_.select_layout(platform::DashboardLayout::Minimalistic);
    if (display_ && options.calibration_grid && !platform::create_optical_calibration_grid(*display_)) {
        canvas_.shutdown();
        lv_display_delete(display_);
        display_ = nullptr;
    }
}
LvglSdlDisplay::~LvglSdlDisplay() {
    canvas_.shutdown();
    if (display_) lv_display_delete(display_);
    if (texture_) SDL_DestroyTexture(texture_);
    lv_deinit();
}
bool LvglSdlDisplay::ready() const noexcept { return texture_ && display_ && canvas_.ready(); }
void LvglSdlDisplay::set_projection_mirrored(bool mirrored) noexcept {
    projection_mirrored_ = mirrored;
    if (ready()) present();
}
bool LvglSdlDisplay::save_screenshot(const char* path) noexcept {
    if (!ready() || !path) return false;
    auto* surface = SDL_CreateRGBSurfaceWithFormatFrom(presented_frame_.data(), width, height,
        16, width * sizeof(std::uint16_t), SDL_PIXELFORMAT_RGB565);
    if (!surface) return false;
    const bool saved = SDL_SaveBMP(surface, path) == 0;
    SDL_FreeSurface(surface);
    return saved;
}
void LvglSdlDisplay::refresh() noexcept {
    if (!ready()) return;
    lv_refr_now(display_);
    if (frame_dirty_) present();
}
void LvglSdlDisplay::process() noexcept {
    if (!ready()) return;
    (void)lv_timer_handler();
    if (frame_dirty_) present();
}
void LvglSdlDisplay::flush(lv_display_t* display, const lv_area_t* area, std::uint8_t* pixels) noexcept {
    auto* self = static_cast<LvglSdlDisplay*>(lv_display_get_user_data(display));
    if (self && area && pixels) self->receive(*area, pixels);
    lv_display_flush_ready(display);
}
void LvglSdlDisplay::receive(const lv_area_t& area, const std::uint8_t* pixels) noexcept {
    const int source_width = area.x2 - area.x1 + 1;
    for (int y = std::max<int>(0, area.y1); y <= std::min<int>(height - 1, area.y2); ++y)
        for (int x = std::max<int>(0, area.x1); x <= std::min<int>(width - 1, area.x2); ++x) {
            const auto offset = ((y - area.y1) * source_width + x - area.x1) * 2;
            panel_ram_[y * width + x] = static_cast<std::uint16_t>(pixels[offset] |
                (static_cast<std::uint16_t>(pixels[offset + 1]) << 8));
        }
    frame_dirty_ = true;
}
void LvglSdlDisplay::present() noexcept {
    if (optical_warp_) {
        (void)optical_warp_->render(panel_ram_,{0,0,width-1,height-1},presented_frame_);
        if (projection_mirrored_)
            for (int y = 0; y < height; ++y)
                std::reverse(presented_frame_.begin()+y*width,presented_frame_.begin()+(y+1)*width);
    } else for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            presented_frame_[y * width + x] = panel_ram_[y * width +
                (projection_mirrored_ ? width - 1 - x : x)];
    (void)SDL_UpdateTexture(texture_, nullptr, presented_frame_.data(), width * sizeof(std::uint16_t));
    (void)SDL_SetRenderDrawColor(&renderer_, 0, 0, 0, 255);
    (void)SDL_RenderClear(&renderer_);
    (void)SDL_RenderCopy(&renderer_, texture_, nullptr, nullptr);
    SDL_RenderPresent(&renderer_);
    frame_dirty_ = false;
}
}  // namespace tesla_headup::simulator
