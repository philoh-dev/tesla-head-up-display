#pragma once

#include "tesla_headup/ports/dashboard_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/swipe_gesture.hpp"
#include "lvgl.h"

#include <memory>

namespace tesla_headup::platform {

enum class DashboardLayout { Minimalistic, Perspective };
class LvglLayoutCanvas;

// Stable output port while the active layout changes.
class LvglDashboardCanvas final : public application::DashboardCanvas {
public:
    LvglDashboardCanvas();
    ~LvglDashboardCanvas() override;
    [[nodiscard]] bool initialize(lv_display_t& display) noexcept;
    [[nodiscard]] bool ready() const noexcept;
    void shutdown() noexcept;
    [[nodiscard]] DashboardLayout layout() const noexcept { return layout_; }
    [[nodiscard]] bool select_layout(DashboardLayout layout) noexcept;
    [[nodiscard]] bool touch(unsigned points, int x, int y, std::uint32_t now) noexcept;
    void cancel_swipe() noexcept { swipe_.cancel(); }
    [[nodiscard]] bool take_layout_changed() noexcept;

    void begin_frame() override;
    void draw_text(const application::TextElement& element) override;
    void draw_symbol(const application::SymbolElement& element) override;
    void draw_edge_gradient(const application::EdgeGradientElement& element) override;
    void draw_power(const application::PowerBarElement& element) override;
    void draw_battery(const application::BatteryChargeElement& element) override;
    void end_frame() override;

private:
    std::unique_ptr<LvglLayoutCanvas> active_;
    lv_display_t* display_{nullptr};
    DashboardLayout layout_{DashboardLayout::Minimalistic};
    SwipeGesture swipe_{};
    bool layout_changed_{false};
};

}  // namespace tesla_headup::platform
