// SPDX-License-Identifier: GPL-3.0-only
// Which controller buttons the Krypt's navigation takes, and what the game still sees. XInput's button bits.
#pragma once
#include <cstdint>

namespace mka::krypt {

class ListPad {
public:
    static constexpr uint16_t kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kCross = 15, kList = 0x100, kStart = 0x40;
    static constexpr uint32_t kAfter = 5000;  // the left stick still starts the way this long after the list
    struct Result {
        uint16_t hidden = 0;        // the game must not see these
        bool opened = false, closed = false, start = false;
        uint16_t moved = 0;         // one of the four directions
    };
    // `cross`: directions of the cross alone, without the left stick. `may_open`: in the Krypt and free to walk.
    Result filter(uint16_t buttons, uint16_t cross, bool may_open, uint32_t now) {
        Result r;
        const uint16_t held = static_cast<uint16_t>((buttons & (kList | kStart)) | (cross & kCross)), fresh = held & ~last_;
        last_ = held;
        hidden_ &= held;  // until each is let go
        if (fresh & kList && may_open && !open_) open_ = r.opened = true;
        if (open_ && !(held & kList && may_open)) open_ = false, r.closed = true, closed_at_ = now ? now : 1;
        if (open_) {
            hidden_ |= kList | (held & kCross) | (held & kStart);
            for (const uint16_t d : {kUp, kDown, kLeft, kRight}) if (fresh & d && !r.moved) r.moved = d;
        }
        if (fresh & kStart && may_open && (open_ || (closed_at_ && now - closed_at_ < kAfter))) r.start = true, hidden_ |= kStart, closed_at_ = 0;
        r.hidden = hidden_;
        return r;
    }
private:
    uint16_t last_ = 0, hidden_ = 0;
    bool open_ = false;
    uint32_t closed_at_ = 0;
};

}  // namespace mka::krypt
