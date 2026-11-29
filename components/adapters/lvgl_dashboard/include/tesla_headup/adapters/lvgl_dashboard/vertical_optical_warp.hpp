#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace tesla_headup::platform {
struct OpticalRect { int x1, y1, x2, y2; };
using VerticalOpticalProfile = std::array<float, 6>;

// Single-view fit from calibration/combiner-29977.json, visually confirmed in 29981.
// dy = c0+c1*x+c2*y+c3*x*x+c4*x*y+c5*y*y, normalized about (300,225).
inline constexpr VerticalOpticalProfile bench_optical_profile{
    -5.68911170F, -0.94011185F, 2.26341897F,
    13.11963461F, -0.79011913F, 4.83250614F};

class VerticalOpticalWarp {
public:
    static constexpr int width = 600, height = 450;
    explicit VerticalOpticalWarp(const VerticalOpticalProfile& profile) noexcept;
    [[nodiscard]] bool valid() const noexcept { return valid_; }
    [[nodiscard]] int source_y_q8(int x, int y) const noexcept;
    [[nodiscard]] OpticalRect affected_output(OpticalRect source) const noexcept;
    [[nodiscard]] bool render(std::span<const std::uint16_t> source, OpticalRect output,
                              std::span<std::uint16_t> pixels) const noexcept;
private:
    std::array<int, width> column_base_{}, column_cross_{};
    std::array<int, height> row_base_{}, row_normalized_{};
    int minimum_shift_{0}, maximum_shift_{0};
    bool valid_{false};
};

// Coalesce LVGL's partial-buffer chunks before remapping. No per-frame allocation.
class OpticalDirtyRegions {
public:
    void add(OpticalRect area) noexcept;
    void clear() noexcept { count_ = 0; }
    [[nodiscard]] std::span<const OpticalRect> areas() const noexcept { return {areas_.data(), count_}; }
private:
    std::array<OpticalRect, 32> areas_{};
    std::size_t count_{0};
};
} // namespace tesla_headup::platform
