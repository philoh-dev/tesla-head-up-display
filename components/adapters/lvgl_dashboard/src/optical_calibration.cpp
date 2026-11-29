#include "tesla_headup/adapters/lvgl_dashboard/optical_calibration.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/speed_font.hpp"
#include <cstdint>

namespace tesla_headup::platform {
namespace {
lv_obj_t* rectangle(lv_obj_t* parent, int x, int y, int width, int height,
                    std::uint32_t color) {
    auto* object = lv_obj_create(parent);
    if (!object) return nullptr;
    lv_obj_remove_style_all(object);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    return object;
}
}

lv_obj_t* create_optical_calibration_grid(lv_display_t& display) noexcept {
    if (lv_display_get_horizontal_resolution(&display) != 600 ||
        lv_display_get_vertical_resolution(&display) != 450) return nullptr;
    auto* root = rectangle(lv_display_get_screen_active(&display), 0, 0, 600, 450, 0);
    if (!root) return nullptr;
    const auto fail = [root]() -> lv_obj_t* { lv_obj_delete(root); return nullptr; };
    // Border sits five pixels inside the physical panel, outside HUD margins.
    if (!rectangle(root, 5, 5, 590, 1, 0xFFFFFF) ||
        !rectangle(root, 5, 444, 590, 1, 0xFFFFFF) ||
        !rectangle(root, 5, 5, 1, 440, 0xFFFFFF) ||
        !rectangle(root, 594, 5, 1, 440, 0xFFFFFF)) return fail();
    for (int column = 0; column < 8; ++column)
        if (!rectangle(root, 20 + column * 80, 25, 1, 401, 0x687078)) return fail();
    for (int row = 0; row < 6; ++row)
        if (!rectangle(root, 20, 25 + row * 80, 561, 1, 0x687078)) return fail();
    for (int row = 0; row < 6; ++row) {
        for (int column = 0; column < 8; ++column) {
            const int x = 20 + column * 80, y = 25 + row * 80;
            if (!rectangle(root, x - 4, y, 9, 1, 0x00FF80) ||
                !rectangle(root, x, y - 4, 1, 9, 0x00FF80)) return fail();
            auto* label = lv_label_create(root);
            if (!label) return fail();
            lv_obj_set_style_text_font(label, &tesla_headup_inter_medium_18, 0);
            lv_obj_set_style_text_color(label, lv_color_white(), 0);
            lv_label_set_text_fmt(label, "%c%d", 'A' + column, row + 1);
            lv_obj_set_pos(label, column == 7 ? x - 29 : x + 7,
                           row == 5 ? y - 26 : y + 7);
        }
    }
    // Cyan marks the physical center, including when projection is mirrored.
    if (!rectangle(root, 290, 225, 21, 1, 0x00CFFF) ||
        !rectangle(root, 300, 215, 1, 21, 0x00CFFF)) return fail();
    return root;
}
} // namespace tesla_headup::platform
