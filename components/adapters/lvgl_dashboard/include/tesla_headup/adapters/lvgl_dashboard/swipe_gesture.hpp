#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace tesla_headup::platform {

// One horizontal swipe per release. A second contact or failed touch read
// blocks recognition until all fingers are lifted.
class SwipeGesture final {
public:
    void cancel() noexcept { blocked_ = true; active_ = false; }
    [[nodiscard]] bool update(unsigned points, int x, int y, std::uint32_t now) noexcept {
        if (points > 1) {
            cancel();
            return false;
        }
        if (points == 0) {
            const bool swiped = active_ && !blocked_ && now - started_at_ <= 1500 &&
                std::abs(last_x_ - start_x_) >= 70 && max_vertical_ <= 60 &&
                std::abs(last_x_ - start_x_) > 2 * std::abs(last_y_ - start_y_);
            active_ = false;
            blocked_ = false;
            return swiped;
        }
        if (blocked_) return false;
        if (!active_) {
            start_x_ = x;
            start_y_ = y;
            started_at_ = now;
            max_vertical_ = 0;
            active_ = true;
        }
        last_x_ = x;
        last_y_ = y;
        max_vertical_ = std::max(max_vertical_, std::abs(y - start_y_));
        return false;
    }

private:
    int start_x_{}, start_y_{}, last_x_{}, last_y_{}, max_vertical_{};
    std::uint32_t started_at_{};
    bool active_{false}, blocked_{false};
};

}  // namespace tesla_headup::platform
