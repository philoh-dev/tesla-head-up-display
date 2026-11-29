#pragma once
#include <charconv>
#include <string_view>
namespace tesla_headup::simulator {
struct PreviewOptions {
    bool preview_perspective{false};
    bool preview_minimalistic{false};
    bool calibration_grid{false};
    bool optical_correction{false};
    bool preview_no_speed_limit{false};
    int preview_speed{135};
    int preview_speed_limit{50};
    std::string_view error{};
    [[nodiscard]] constexpr int output_width() const noexcept { return 600; }
    [[nodiscard]] constexpr int output_height() const noexcept { return 450; }
    [[nodiscard]] static PreviewOptions parse(int count, const char* const* args) noexcept {
        PreviewOptions options;
        for (int index = 1; index < count; ++index) {
            const std::string_view arg{args[index]};
            if (arg == "--screenshot" && index + 1 < count) { ++index; }
            else if (arg == "--preview-perspective") options.preview_perspective = true;
            else if (arg == "--preview-minimalistic") options.preview_minimalistic = true;
            else if (arg == "--calibration-grid") options.calibration_grid = true;
            else if (arg == "--optical-correction") options.optical_correction = true;
            else if (arg == "--preview-no-speed-limit") options.preview_no_speed_limit = true;
            else if (arg == "--preview-speed" || arg == "--preview-speed-limit") {
                const bool limit = arg == "--preview-speed-limit";
                if (++index >= count) { options.error = "Preview speed requires an integer value"; return options; }
                const std::string_view value{args[index]};
                int parsed = 0;
                const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
                if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                    parsed < (limit ? 1 : 0) || parsed > (limit ? 150 : 400)) {
                    options.error = "Preview speed must be 0..400; speed limit must be 1..150";
                    return options;
                }
                (limit ? options.preview_speed_limit : options.preview_speed) = parsed;
            } else if (arg.starts_with("--rgb") || arg.starts_with("--origin-") || arg == "--diagnostic-pattern") {
                options.error = "Only the Waveshare 600x450 surface is supported";
                return options;
            }
        }
        return options;
    }
};
}  // namespace tesla_headup::simulator
