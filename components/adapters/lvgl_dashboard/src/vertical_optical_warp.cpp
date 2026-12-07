#include "tesla_headup/adapters/lvgl_dashboard/vertical_optical_warp.hpp"
#include <algorithm>
#include <cmath>

namespace tesla_headup::platform {
namespace {
std::uint16_t mix(std::uint16_t a, std::uint16_t b, unsigned fraction) {
    const unsigned inverse = 256 - fraction;
    // Expand R/B to 16 bits apart before weighting. Their RGB565 spacing is
    // insufficient for eight fraction bits and would leak red into blue.
    const unsigned a_rb = ((a & 0xF800U) << 5) | (a & 31U);
    const unsigned b_rb = ((b & 0xF800U) << 5) | (b & 31U);
    const unsigned rb = (a_rb * inverse + b_rb * fraction) >> 8;
    return static_cast<std::uint16_t>(
        ((rb >> 5) & 0xF800U) | (rb & 31U) |
        ((((a & 0x07E0U) * inverse + (b & 0x07E0U) * fraction) >> 8) & 0x07E0U));
}
OpticalRect unite(OpticalRect a, OpticalRect b) {
    return {std::min(a.x1,b.x1),std::min(a.y1,b.y1),std::max(a.x2,b.x2),std::max(a.y2,b.y2)};
}
bool touching(OpticalRect a, OpticalRect b) {
    return a.x1 <= b.x2+1 && b.x1 <= a.x2+1 && a.y1 <= b.y2+1 && b.y1 <= a.y2+1;
}
}
VerticalOpticalWarp::VerticalOpticalWarp(const VerticalOpticalProfile& c, float top_width) noexcept {
    if (!std::isfinite(top_width) || top_width < 0.5F || top_width > 1.0F) return;
    horizontal_margin_ = static_cast<int>(std::ceil((width-1) * 0.5F * (1.0F-top_width)));
    for (int y = 0; y < height; ++y) {
        // Anchor the taper at the two white border lines, y=5 and y=444.
        float t = std::clamp((y-5.0F)/439.0F, 0.0F, 1.0F);
        inverse_width_q16_[y] = static_cast<int>(std::lround(65536.0F / (top_width+(1.0F-top_width)*t)));
    }
    float bound = 0;
    for (auto value : c) { if (!std::isfinite(value)) return; bound += std::abs(value); }
    if (bound > 32) return; // Reject unsafe/excessive profiles rather than folding the image.
    for (int x = 0; x < width; ++x) {
        const float nx = (x - 300) / 300.0F;
        column_base_[x] = static_cast<int>(std::lround((c[1]*nx+c[3]*nx*nx)*256));
        column_cross_[x] = static_cast<int>(std::lround(c[4]*nx*256));
    }
    for (int y = 0; y < height; ++y) {
        const float ny = (y - 225) / 225.0F;
        row_base_[y] = static_cast<int>(std::lround((y+c[0]+c[2]*ny+c[5]*ny*ny)*256));
        row_normalized_[y] = static_cast<int>(std::lround(ny*256));
    }
    int lo = 0, hi = 0;
    for (int x = 0; x < width; ++x) for (int y = 0; y < height; ++y) {
        const int sample = source_y_q8(x,y);
        if (y && sample <= source_y_q8(x,y-1)) return;
        lo = std::min(lo, sample-y*256); hi = std::max(hi, sample-y*256);
    }
    minimum_shift_ = static_cast<int>(std::floor(lo/256.0F));
    maximum_shift_ = static_cast<int>(std::ceil(hi/256.0F));
    valid_ = true;
}
int VerticalOpticalWarp::source_y_q8(int x, int y) const noexcept {
    return row_base_[y]+column_base_[x]+column_cross_[x]*row_normalized_[y]/256;
}
OpticalRect VerticalOpticalWarp::affected_output(OpticalRect r) const noexcept {
    if (horizontal_margin_) {
        r.x1 = std::max(0, r.x1-horizontal_margin_-1) & ~1;
        r.x2 = std::min(width-1, (r.x2+horizontal_margin_+1) | 1);
    }
    r.y1 = std::max(0, r.y1-maximum_shift_-1) & ~1;
    r.y2 = std::min(height-1, (r.y2-minimum_shift_+1) | 1);
    return r;
}
bool VerticalOpticalWarp::render(std::span<const std::uint16_t> source, OpticalRect r,
                                 std::span<std::uint16_t> pixels) const noexcept {
    if (!valid_ || source.size() < width*height || r.x1 < 0 || r.y1 < 0 ||
        r.x2 >= width || r.y2 >= height || r.x2 < r.x1 || r.y2 < r.y1 ||
        pixels.size() < static_cast<std::size_t>((r.x2-r.x1+1)*(r.y2-r.y1+1))) return false;
    std::size_t index = 0;
    for (int y = r.y1; y <= r.y2; ++y) for (int x = r.x1; x <= r.x2; ++x) {
        const int sy = source_y_q8(x,y);
        if (sy < 0 || sy > (height-1)*256) { pixels[index++] = 0; continue; }
        const int row = sy >> 8;
        const int next = std::min(row+1,height-1);
        // Map backwards from the centered trapezoid, using the vertically
        // corrected source row so the previous bow correction stays in place.
        const int inv = inverse_width_q16_[row] +
            (inverse_width_q16_[next]-inverse_width_q16_[row])*(sy & 255)/256;
        const int sx = (width-1)*128 + ((2*x-(width-1))*inv)/512;
        if (sx < 0 || sx > (width-1)*256) { pixels[index++] = 0; continue; }
        const int col = sx >> 8, right = std::min(col+1,width-1);
        auto a = source[row*width+col], b = source[next*width+col];
        if (sx & 255) {
            a = mix(a,source[row*width+right],sx & 255);
            b = mix(b,source[next*width+right],sx & 255);
        }
        pixels[index++] = a == b ? a : mix(a, b, static_cast<unsigned>(sy & 255));
    }
    return true;
}
void OpticalDirtyRegions::add(OpticalRect area) noexcept {
    for (std::size_t i = 0; i < count_;) {
        if (touching(area,areas_[i])) {
            area = unite(area,areas_[i]); areas_[i] = areas_[--count_]; i = 0;
        } else ++i;
    }
    if (count_ == areas_.size()) {
        for (auto existing : areas()) area = unite(area,existing);
        count_ = 0;
    }
    areas_[count_++] = area;
}
} // namespace tesla_headup::platform
