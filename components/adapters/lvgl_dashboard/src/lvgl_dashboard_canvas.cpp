#include "tesla_headup/adapters/lvgl_dashboard/lvgl_dashboard_canvas.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/lvgl_layout_canvas.hpp"

#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif

#include <new>
#include <utility>

namespace tesla_headup::platform {
namespace {

std::unique_ptr<LvglLayoutCanvas> make_layout(DashboardLayout layout) {

    if (layout == DashboardLayout::Perspective)
        return std::unique_ptr<LvglLayoutCanvas>{new (std::nothrow) LvglPerspectiveCanvas};
    return std::unique_ptr<LvglLayoutCanvas>{new (std::nothrow) LvglMinimalisticCanvas};

}

}  // namespace

LvglDashboardCanvas::LvglDashboardCanvas() {
#if CONFIG_TESLA_HEADUP_DASHBOARD_LAYOUT_PERSPECTIVE || defined(TESLA_HEADUP_DASHBOARD_LAYOUT_PERSPECTIVE)
    layout_ = DashboardLayout::Perspective;
#endif
}
LvglDashboardCanvas::~LvglDashboardCanvas() { shutdown(); }

bool LvglDashboardCanvas::initialize(lv_display_t& display) noexcept {
    if (lv_display_get_horizontal_resolution(&display) != 600 ||
        lv_display_get_vertical_resolution(&display) != 450) return false;
    if (ready()) return true;
    auto candidate = make_layout(layout_);
    if (!candidate || !candidate->initialize(display)) return false;
    active_ = std::move(candidate);
    display_ = &display;
    return true;
}

bool LvglDashboardCanvas::ready() const noexcept { return active_ && active_->ready(); }
void LvglDashboardCanvas::shutdown() noexcept {
    active_.reset();
    display_ = nullptr;
    swipe_ = {};
    layout_changed_ = false;
}

bool LvglDashboardCanvas::select_layout(DashboardLayout layout) noexcept {
    if (!ready() || layout == layout_) return false;
    auto candidate = make_layout(layout);
    if (!candidate || !candidate->initialize(*display_)) return false;
    active_ = std::move(candidate);
    layout_ = layout;
    layout_changed_ = true;
    lv_obj_invalidate(lv_display_get_screen_active(display_));
    return true;
}

bool LvglDashboardCanvas::touch(unsigned points, int x, int y, std::uint32_t now) noexcept {
    if (!ready() || lv_display_get_horizontal_resolution(display_) != 600 ||
        lv_display_get_vertical_resolution(display_) != 450) return false;
    if (!swipe_.update(points, x, y, now)) return false;
    return select_layout(layout_ == DashboardLayout::Minimalistic
        ? DashboardLayout::Perspective : DashboardLayout::Minimalistic);
}

bool LvglDashboardCanvas::take_layout_changed() noexcept {
    return std::exchange(layout_changed_, false);
}

void LvglDashboardCanvas::begin_frame() { if (active_) active_->begin_frame(); }
void LvglDashboardCanvas::draw_text(const application::TextElement& e) { if (active_) active_->draw_text(e); }
void LvglDashboardCanvas::draw_symbol(const application::SymbolElement& e) { if (active_) active_->draw_symbol(e); }
void LvglDashboardCanvas::draw_edge_gradient(const application::EdgeGradientElement& e) { if (active_) active_->draw_edge_gradient(e); }
void LvglDashboardCanvas::draw_power(const application::PowerBarElement& e) { if (active_) active_->draw_power(e); }
void LvglDashboardCanvas::draw_battery(const application::BatteryChargeElement& e) { if (active_) active_->draw_battery(e); }
void LvglDashboardCanvas::end_frame() { if (active_) active_->end_frame(); }

}  // namespace tesla_headup::platform
