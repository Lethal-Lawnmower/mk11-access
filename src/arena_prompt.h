// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>

namespace mka {

// The game's button prompt at a part of the arena, for one player. The game switches it off and on again
// while the fighter moves about at one object, so a prompt that returns at once is not a new one.
// Evidence: "Arena objects" in docs/engine-findings.md.
class ArenaPrompt {
public:
    // True when the player has just come to an object.
    bool shown(bool on, uint32_t now) {
        if (on_ == on) return false;
        on_ = on;
        if (!on) { off_since_ = now; return false; }
        const bool flicker = seen_ && now - off_since_ < kFlickerMs;
        seen_ = true;
        return !flicker;
    }

private:
    static constexpr uint32_t kFlickerMs = 300;
    bool on_ = false, seen_ = false;  // seen_: has been on before, so off_since_ means something
    uint32_t off_since_ = 0;
};

}
