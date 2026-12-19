// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>

#include "settings_menu.h"

// The game's own button code. It makes the same one of an XInput pad (Xbox pads, Steam Input) and of a DirectInput pad
// (a PlayStation controller without Steam Input), so the mod reads this instead of XInput. The names come from the
// table in the game, see "Controllers" in docs/engine-findings.md. The directions hold the cross and the left stick.
namespace mka {

struct PadBit { uint32_t game; uint16_t xinput; };
inline constexpr PadBit kPadBits[] = {
    {0x1, 0x1}, {0x2, 0x2}, {0x4, 0x4}, {0x8, 0x8},                          // up, down, left, right
    {0x10, 0x4000}, {0x20, 0x8000}, {0x40, 0x1000}, {0x80, 0x2000},          // X, Y, A, B
    {0x100, 0x20}, {0x200, 0x10},                                            // Select, Start
    {0x400, 0x100}, {0x4000, 0x200}, {0x2000, 0x40}, {0x20000, 0x80},        // shoulders, stick clicks
};
inline constexpr uint32_t kPadLeftTrigger = 0x800, kPadRightTrigger = 0x8000;

struct Sticks { int16_t lx, ly, rx, ry; };

inline PadInput pad_from_game(uint32_t code, const Sticks& sticks) {
    PadInput pad = {0, 0, 0, sticks.lx, sticks.ly, sticks.rx, sticks.ry};
    for (const PadBit& bit : kPadBits) if (code & bit.game) pad.buttons |= bit.xinput;
    if (code & kPadLeftTrigger) pad.left_trigger = 255;
    if (code & kPadRightTrigger) pad.right_trigger = 255;
    return pad;
}

// `code` without what `seen`, the pad as the game may see it, no longer holds. Unknown bits stay.
inline uint32_t pad_to_game(uint32_t code, const PadInput& seen) {
    for (const PadBit& bit : kPadBits) if (!(seen.buttons & bit.xinput)) code &= ~bit.game;
    if (!seen.left_trigger) code &= ~kPadLeftTrigger;
    if (!seen.right_trigger) code &= ~kPadRightTrigger;
    return code;
}

}  // namespace mka
