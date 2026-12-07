#include "test.hpp"
#include "tesla_headup/adapters/lvgl_dashboard/vertical_optical_warp.hpp"
#include <algorithm>
#include <limits>
#include <vector>

using namespace tesla_headup::platform;

TEST_CASE("Optical identity preserves every RGB565 pixel including frame edges") {
    VerticalOpticalWarp warp{VerticalOpticalProfile{}};
    CHECK(warp.valid());
    std::vector<std::uint16_t> source(600*450), output(source.size());
    for (std::size_t i = 0; i < source.size(); ++i) source[i] = static_cast<std::uint16_t>(i*37);
    CHECK(warp.render(source,{0,0,599,449},output));
    CHECK(output == source);
    CHECK(!warp.render(source,{-1,0,20,20},output));
    CHECK(!warp.render(source,{0,0,599,449},std::span<std::uint16_t>{output.data(),4}));
}

TEST_CASE("Optical sampling uses the forward displacement with vertical bilinear RGB565 blending") {
    VerticalOpticalWarp half{{0.5F,0,0,0,0,0}};
    VerticalOpticalWarp one{{1,0,0,0,0,0}};
    std::vector<std::uint16_t> source(600*450), output(source.size());
    std::fill(source.begin()+600,source.begin()+1200,0xFFFF);
    CHECK(half.render(source,{0,0,599,449},output));
    CHECK_EQ(output[0],0x7BEFU); // Half black / half white, independently in R/G/B.
    CHECK(one.render(source,{0,0,599,449},output));
    CHECK_EQ(output[0],0xFFFFU);
    CHECK_EQ(output[449*600],0U); // Outside the source becomes true black, not a repeated edge.
}

TEST_CASE("Trial optical profile preserves black and has no folded scanlines") {
    VerticalOpticalWarp warp{bench_optical_profile, housing_top_width};
    CHECK(warp.valid());
    for (int x = 0; x < 600; ++x)
        for (int y = 1; y < 450; ++y)
            CHECK(warp.source_y_q8(x,y) > warp.source_y_q8(x,y-1));
    std::vector<std::uint16_t> source(600*450), output(source.size(),0xFFFF);
    CHECK(warp.render(source,{0,0,599,449},output));
    CHECK(std::all_of(output.begin(),output.end(),[](auto p) { return p == 0; }));
    CHECK(!VerticalOpticalWarp(VerticalOpticalProfile{100,0,0,0,0,0}).valid());
    CHECK(!VerticalOpticalWarp(VerticalOpticalProfile{
        std::numeric_limits<float>::quiet_NaN(),0,0,0,0,0}).valid());
}

TEST_CASE("Optical RGB565 interpolation does not leak between color channels at any fraction") {
    std::vector<std::uint16_t> source(600*450), pixel(1);
    for (unsigned fraction = 0; fraction < 256; ++fraction) {
        VerticalOpticalWarp warp{{fraction/256.0F,0,0,0,0,0}};
        for (const auto a : {0U,0xFFFFU,0xF800U,0x07E0U,0x001FU,0x6878U}) {
            for (const auto b : {0U,0xFFFFU,0xF800U,0x07E0U,0x001FU,0x1234U}) {
                source[0] = a; source[600] = b;
                const auto channel = [=](unsigned mask, unsigned shift) {
                    return ((((a>>shift)&mask)*(256-fraction)+((b>>shift)&mask)*fraction)>>8)<<shift;
                };
                const auto expected = channel(31,11)|channel(63,5)|channel(31,0);
                CHECK(warp.render(source,{0,0,0,0},pixel));
                CHECK_EQ(pixel[0],expected);
            }
        }
    }
}

TEST_CASE("Optical dirty bounds reproduce full remapping after color changes and clearing") {
    VerticalOpticalWarp warp{bench_optical_profile, housing_top_width};
    std::vector<std::uint16_t> source(600*450), incremental(source.size()), full(source.size());
    for (std::size_t i = 0; i < source.size(); ++i) source[i] = static_cast<std::uint16_t>(i*13);
    CHECK(warp.render(source,{0,0,599,449},incremental));
    const OpticalRect changed{200,100,279,179};
    const auto area = warp.affected_output(changed);
    CHECK_EQ(area.y1 & 1,0); CHECK_EQ(area.y2 & 1,1);
    std::vector<std::uint16_t> chunk((area.x2-area.x1+1)*(area.y2-area.y1+1));
    for (const auto color : {0xFFFFU,0U}) {
        for (int y = changed.y1; y <= changed.y2; ++y)
            std::fill(source.begin()+y*600+changed.x1,source.begin()+y*600+changed.x2+1,color);
        CHECK(warp.render(source,area,chunk));
        for (int y = area.y1; y <= area.y2; ++y)
            std::copy_n(chunk.begin()+(y-area.y1)*(area.x2-area.x1+1),area.x2-area.x1+1,
                        incremental.begin()+y*600+area.x1);
        CHECK(warp.render(source,{0,0,599,449},full));
        CHECK(full == incremental);
    }
}

TEST_CASE("Optical dirty chunks merge transitively and overflow preserves coverage") {
    OpticalDirtyRegions regions;
    regions.add({0,0,19,19}); regions.add({0,40,19,59}); regions.add({0,20,19,39});
    CHECK_EQ(regions.areas().size(),1U);
    CHECK_EQ(regions.areas()[0].y2,59);
    regions.clear();
    for (int x = 0; x < 600; x += 10) regions.add({x,50,x+1,51});
    CHECK(regions.areas().size() <= 32);
    for (int x = 0; x < 600; x += 10)
        CHECK(std::any_of(regions.areas().begin(),regions.areas().end(),[x](auto r) {
            return r.x1 <= x && r.x2 >= x+1 && r.y1 <= 50 && r.y2 >= 51;
        }));
}
