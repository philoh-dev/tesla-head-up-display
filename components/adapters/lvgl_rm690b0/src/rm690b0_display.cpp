// Register settings adapted from Waveshare's Apache-2.0 reference.
// Modified transport, reset selection and LVGL integration for this project.
// See NOTICE and licenses/Apache-2.0.txt.
#include "tesla_headup/adapters/lvgl_rm690b0/rm690b0_display.hpp"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <new>

namespace tesla_headup::platform {
namespace {

constexpr char tag[] = "waveshare_241";
constexpr auto spi_host = SPI2_HOST;
constexpr int buffer_lines = 20;
constexpr int buffer_pixels = Rm690b0Display::logical_width * buffer_lines;
constexpr std::size_t buffer_bytes = buffer_pixels * sizeof(std::uint16_t);
constexpr int expander_address = 0x20;

constexpr int transfer_rows(int width) {
    // Panel windows start on an even row and end on an odd row.
    return (buffer_pixels / width) & ~1;
}
static_assert(transfer_rows(Rm690b0Display::logical_width) == buffer_lines);
static_assert(transfer_rows(44) >= 236); // A full corrected lane fits in one window.
static_assert(transfer_rows(376) == 30); // 31 rows fit in memory, but the panel needs pairs.

std::uint32_t milliseconds() {
    return static_cast<std::uint32_t>(esp_timer_get_time() / 1000);
}

esp_err_t expander_write(i2c_master_dev_handle_t device, std::uint8_t reg,
                         std::uint8_t value) {
    const std::uint8_t bytes[]{reg, value};
    return i2c_master_transmit(device, bytes, sizeof(bytes), 1000);
}

}  // namespace

esp_err_t Rm690b0Display::reset_panel() noexcept {
    i2c_master_bus_config_t bus_config{};
    bus_config.i2c_port = I2C_NUM_0;
    bus_config.sda_io_num = GPIO_NUM_47;
    bus_config.scl_io_num = GPIO_NUM_48;
    bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_config.flags.enable_internal_pullup = true;
    i2c_master_bus_handle_t bus = nullptr;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), tag, "I2C bus");
    i2c_device_config_t config{};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = expander_address;
    config.scl_speed_hz = 400000;
    i2c_master_dev_handle_t expander = nullptr;
    esp_err_t result = i2c_master_bus_add_device(bus, &config, &expander);
    if (result == ESP_OK) {
        // Read-modify-write preserves unused expansion pins and interrupt inputs.
        constexpr std::uint8_t output_register = 1;
        constexpr std::uint8_t config_register = 3;
        std::uint8_t output = 0;
        std::uint8_t direction = 0;
        result = i2c_master_transmit_receive(
            expander, &output_register, 1, &output, 1, 1000);
        if (result == ESP_OK) {
            result = i2c_master_transmit_receive(
                expander, &config_register, 1, &direction, 1, 1000);
        }
        constexpr std::uint8_t pin = (1U << 0) | (1U << 1); // OLED and touch reset.

        if (result == ESP_OK) result = expander_write(expander, 1, output | pin);
        if (result == ESP_OK) result = expander_write(expander, 3, direction & ~pin);
        if (result == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(100));
            result = expander_write(expander, 1, output & ~pin);
        }
        if (result == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(100));
            result = expander_write(expander, 1, output | pin);
        }

        (void)i2c_master_bus_rm_device(expander);
    }
    if (result == ESP_OK) i2c_bus_ = bus;
    else (void)i2c_del_master_bus(bus);
    vTaskDelay(pdMS_TO_TICKS(200));
    return result;
}

esp_err_t Rm690b0Display::command(
    std::uint8_t cmd, const void* data, std::size_t size) noexcept {
    spi_transaction_t transfer{};
    transfer.cmd = 0x02;
    transfer.addr = static_cast<std::uint32_t>(cmd) << 8;
    transfer.tx_buffer = data;
    transfer.length = size * 8;
    return spi_device_polling_transmit(static_cast<spi_device_handle_t>(spi_), &transfer);
}

esp_err_t Rm690b0Display::set_optical_correction(bool enabled) noexcept {
    if (spi_ != nullptr || display_ != nullptr) return ESP_ERR_INVALID_STATE;
    optical_correction_requested_ = enabled;
    return ESP_OK;
}

esp_err_t Rm690b0Display::initialize() noexcept {
    if (ready()) return ESP_OK;
    // A partially initialized device must be rebooted before another attempt.
    if (spi_ != nullptr) return ESP_ERR_INVALID_STATE;
    ESP_RETURN_ON_ERROR(reset_panel(), tag, "panel reset");
    spi_bus_config_t bus{};
    bus.sclk_io_num = 10;
    bus.data0_io_num = 11;
    bus.data1_io_num = 12;
    bus.data2_io_num = 13;
    bus.data3_io_num = 14;
    bus.max_transfer_sz = buffer_bytes;
    ESP_RETURN_ON_ERROR(spi_bus_initialize(spi_host, &bus, SPI_DMA_CH_AUTO), tag, "QSPI bus");
    spi_device_interface_config_t device{};
    device.command_bits = 8;
    device.address_bits = 24;
    device.clock_speed_hz = 40000000;
    device.spics_io_num = 9;
    device.flags = SPI_DEVICE_HALFDUPLEX;
    device.queue_size = 1;
    spi_device_handle_t spi = nullptr;
    ESP_RETURN_ON_ERROR(spi_bus_add_device(spi_host, &device, &spi), tag, "QSPI device");
    spi_ = spi;

    // RM690B0 register settings from Waveshare's V2 reference. Landscape MADCTL
    // is 0x30. Every pixel write supplies its own full address window.
    constexpr std::array<std::array<std::uint8_t, 2>, 8> registers{{
        {0xFE, 0x20}, {0x26, 0x0A}, {0x24, 0x80}, {0xFE, 0x00},
        {0x3A, 0x55}, {0xC2, 0x00}, {0x51, 0x00}, {0x36, 0x30},
    }};
    for (const auto& entry : registers) {
        ESP_RETURN_ON_ERROR(command(entry[0], &entry[1], 1), tag, "panel register");
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    ESP_RETURN_ON_ERROR(command(0x11), tag, "sleep out");
    vTaskDelay(pdMS_TO_TICKS(80));
    ESP_RETURN_ON_ERROR(command(0x29), tag, "display on");
    vTaskDelay(pdMS_TO_TICKS(10));
    buffer_ = heap_caps_malloc(buffer_bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (buffer_ == nullptr) return ESP_ERR_NO_MEM;
    if (optical_correction_requested_) {
        optical_warp_.reset(new (std::nothrow) VerticalOpticalWarp(bench_optical_profile, housing_top_width));
        if (!optical_warp_ || !optical_warp_->valid()) return ESP_ERR_INVALID_ARG;
        optical_frame_ = static_cast<std::uint16_t*>(heap_caps_calloc(
            logical_width * logical_height, sizeof(std::uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!optical_frame_) return ESP_ERR_NO_MEM;
        ESP_LOGI(tag, "Single-view optical correction enabled (29906 housing taper; bottom target +3 percent)");
    }
    // Clear controller RAM while brightness is zero, including untouched margins.
    std::fill_n(static_cast<std::uint8_t*>(buffer_), buffer_bytes, 0);
    for (int y = 0; y < logical_height; y += buffer_lines) {
        const lv_area_t area{0, y, logical_width - 1,
                             std::min(y + buffer_lines, logical_height) - 1};
        ESP_RETURN_ON_ERROR(write_pixels(area, static_cast<std::uint8_t*>(buffer_)),
                            tag, "clear panel");
    }
    lv_init();
    lv_tick_set_cb(milliseconds);
    display_ = lv_display_create(logical_width, logical_height);
    if (display_ == nullptr) return ESP_ERR_NO_MEM;
    lv_timer_set_period(lv_display_get_refr_timer(display_), 20);
    lv_display_set_color_format(display_, LV_COLOR_FORMAT_RGB565);
    lv_display_set_user_data(display_, this);
    lv_display_set_flush_cb(display_, flush);
    lv_display_add_event_cb(display_, round_area, LV_EVENT_INVALIDATE_AREA, this);
    lv_display_set_buffers(display_, buffer_, nullptr, buffer_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    if (!canvas_.initialize(*display_)) return ESP_ERR_NO_MEM;
    i2c_device_config_t touch_config{};
    touch_config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    touch_config.device_address = 0x38; // FT6336 register interface.
    touch_config.scl_speed_hz = 400000;
    i2c_master_dev_handle_t touch = nullptr;
    auto touch_result = i2c_master_probe(
        static_cast<i2c_master_bus_handle_t>(i2c_bus_), touch_config.device_address, 100);
    if (touch_result == ESP_OK) {
        touch_result = i2c_master_bus_add_device(
            static_cast<i2c_master_bus_handle_t>(i2c_bus_), &touch_config, &touch);
    }
    if (touch_result == ESP_OK) {
        touch_device_ = touch;
        ESP_LOGI(tag, "FT6336 touch enabled; swipe left/right to switch HUD");
    } else {
        ESP_LOGW(tag, "Could not initialize touch: %s", esp_err_to_name(touch_result));
    }
    ESP_RETURN_ON_ERROR(set_brightness_percent(brightness_), tag, "brightness");
    return ESP_OK;
}

void Rm690b0Display::round_area(lv_event_t* event) {
    auto* area = static_cast<lv_area_t*>(lv_event_get_param(event));
    // The panel requires even starts and odd ends on both axes.
    area->x1 &= ~1;
    area->y1 &= ~1;
    area->x2 = std::min<int>(area->x2 | 1, logical_width - 1);
    area->y2 = std::min<int>(area->y2 | 1, logical_height - 1);
}

esp_err_t Rm690b0Display::write_pixels(
    const lv_area_t& area, std::uint8_t* pixels) noexcept {
    if (pixels == nullptr || area.x1 < 0 || area.y1 < 0 ||
        area.x2 >= logical_width || area.y2 >= logical_height ||
        area.x2 < area.x1 || area.y2 < area.y1) return ESP_ERR_INVALID_ARG;
    const int width = area.x2 - area.x1 + 1;
    const int height = area.y2 - area.y1 + 1;
    // Keep LVGL layers in native RGB565, then convert once to QSPI wire order.
    lv_draw_sw_rgb565_swap(pixels, static_cast<std::uint32_t>(width * height));
    // Mirror whole RGB565 pixels without altering their wire byte order.
    if (mirrored_) {
        for (int y = 0; y < height; ++y) {
            auto* row = pixels + y * width * 2;
            for (int x = 0; x < width / 2; ++x) {
                std::swap(row[x * 2], row[(width - x - 1) * 2]);
                std::swap(row[x * 2 + 1], row[(width - x - 1) * 2 + 1]);
            }
        }
    }
    const int x1 = mirrored_ ? logical_width - 1 - area.x2 : area.x1;
    const int x2 = mirrored_ ? logical_width - 1 - area.x1 : area.x2;
    const std::uint8_t columns[]{
        static_cast<std::uint8_t>(x1 >> 8), static_cast<std::uint8_t>(x1),
        static_cast<std::uint8_t>(x2 >> 8), static_cast<std::uint8_t>(x2)};
    const std::uint8_t rows[]{
        static_cast<std::uint8_t>(area.y1 >> 8), static_cast<std::uint8_t>(area.y1),
        static_cast<std::uint8_t>(area.y2 >> 8), static_cast<std::uint8_t>(area.y2)};
    ESP_RETURN_ON_ERROR(command(0x2A, columns, sizeof(columns)), tag, "columns");
    ESP_RETURN_ON_ERROR(command(0x2B, rows, sizeof(rows)), tag, "rows");
    spi_transaction_t transfer{};
    transfer.flags = SPI_TRANS_MODE_QIO;
    transfer.cmd = 0x32;
    transfer.addr = 0x2C00;
    transfer.tx_buffer = pixels;
    transfer.length = static_cast<std::size_t>(width) * height * 16;
    return spi_device_polling_transmit(static_cast<spi_device_handle_t>(spi_), &transfer);
}

void Rm690b0Display::transmit_area(const lv_area_t& area, std::uint8_t* pixels) noexcept {
    const auto started = esp_timer_get_time();
    ESP_ERROR_CHECK_WITHOUT_ABORT(write_pixels(area, pixels));
    transfer_microseconds_ += esp_timer_get_time() - started;
    transferred_bytes_ += static_cast<std::uint64_t>(area.x2-area.x1+1)*(area.y2-area.y1+1)*2;
}

void Rm690b0Display::flush(
    lv_display_t* display, const lv_area_t* area, std::uint8_t* pixels) {
    auto* self = static_cast<Rm690b0Display*>(lv_display_get_user_data(display));
    const bool last = lv_display_flush_is_last(display);
    if (self->optical_warp_) {
        // Preserve native, unmirrored RGB565 before the DMA buffer is reused.
        const auto width = area->x2-area->x1+1;
        for (int y = area->y1; y <= area->y2; ++y)
            std::memcpy(self->optical_frame_ + y*logical_width + area->x1,
                        pixels + (y-area->y1)*width*2, static_cast<std::size_t>(width)*2);
        self->optical_dirty_.add(self->optical_warp_->affected_output(
            {area->x1,area->y1,area->x2,area->y2}));
        if (last) {
            // Merge partial flushes first, avoiding a warp halo per 20-line chunk.
            for (const auto region : self->optical_dirty_.areas()) {
                const int rows = transfer_rows(region.x2 - region.x1 + 1);
                for (int y = region.y1; y <= region.y2; y += rows) {
                    const int bottom = std::min(y + rows - 1, region.y2);
                    const OpticalRect rect{region.x1,y,region.x2,bottom};
                    const bool rendered = self->optical_warp_->render(
                        {self->optical_frame_,logical_width*logical_height}, rect,
                        {static_cast<std::uint16_t*>(self->buffer_),buffer_pixels});
                    if (rendered) {
                        const lv_area_t output{rect.x1,rect.y1,rect.x2,rect.y2};
                        self->transmit_area(output,static_cast<std::uint8_t*>(self->buffer_));
                    } else ESP_LOGE(tag,"Optical remap rejected an output region");
                }
            }
            self->optical_dirty_.clear();
        }
    } else self->transmit_area(*area,pixels);
    if (last) ++self->frame_count_;
    // Polling DMA has finished before LVGL can reuse the buffer.
    lv_display_flush_ready(display);
}

void Rm690b0Display::set_projection_mirrored(bool mirrored) noexcept {
    if (mirrored_ == mirrored) return;
    mirrored_ = mirrored;
    if (ready()) lv_obj_invalidate(lv_display_get_screen_active(display_));
}

esp_err_t Rm690b0Display::set_brightness_percent(std::uint8_t percent) noexcept {
    if (percent > 100) return ESP_ERR_INVALID_ARG;
    if (spi_ != nullptr) {
        const auto level = static_cast<std::uint8_t>((percent * 255U + 50U) / 100U);
        ESP_RETURN_ON_ERROR(command(0x51, &level, 1), tag, "brightness register");
    }
    brightness_ = percent;
    return ESP_OK;
}

void Rm690b0Display::process() noexcept {
    if (ready()) {
        poll_touch();
        const auto started = esp_timer_get_time();
        (void)lv_timer_handler();
        render_microseconds_ += esp_timer_get_time() - started;
        const auto now = milliseconds();
        if (performance_window_ == 0) performance_window_ = now;
        const auto elapsed = now - performance_window_;
        if (elapsed >= 5000) {
            const auto fps10 = frame_count_ * 10000U / elapsed;
            ESP_LOGI(tag, "render fps=%lu.%lu frames=%lu avg=%llu ms transfer=%llu ms bytes/frame=%llu",
                static_cast<unsigned long>(fps10 / 10), static_cast<unsigned long>(fps10 % 10),
                static_cast<unsigned long>(frame_count_),
                frame_count_ ? render_microseconds_ / frame_count_ / 1000 : 0ULL,
                frame_count_ ? transfer_microseconds_ / frame_count_ / 1000 : 0ULL,
                frame_count_ ? transferred_bytes_ / frame_count_ : 0ULL);
            performance_window_ = now;
            frame_count_ = 0;
            render_microseconds_ = transfer_microseconds_ = transferred_bytes_ = 0;
        }
    }
}

void Rm690b0Display::poll_touch() noexcept {
    const auto now = milliseconds();
    if (touch_device_ == nullptr || now - last_touch_poll_ < 20) return;
    last_touch_poll_ = now;
    constexpr std::uint8_t first_register = 0x02;
    std::array<std::uint8_t, 7> data{};
    const auto result = i2c_master_transmit_receive(
        static_cast<i2c_master_dev_handle_t>(touch_device_),
        &first_register, 1, data.data(), data.size(), 20);
    if (result != ESP_OK) {
        canvas_.cancel_swipe();
        return;
    }
    const unsigned points = data[0] & 0x0F;
    const int native_x = ((data[1] & 0x0F) << 8) | data[2];
    const int native_y = ((data[3] & 0x0F) << 8) | data[4];
    if (points != 0 && (native_x >= 450 || native_y >= 600)) {
        canvas_.cancel_swipe();
        return;
    }
    // Manufacturer landscape mapping: swap axes and invert the logical Y axis.
    // Swipe recognition uses physical coordinates, independent of HUD mirroring.
    if (canvas_.touch(points, native_y, 449 - native_x, now)) {
        ESP_LOGI(tag, "HUD layout: %s",
            canvas_.layout() == DashboardLayout::Perspective ? "perspective" : "minimalistic");
    }
}

}  // namespace tesla_headup::platform
