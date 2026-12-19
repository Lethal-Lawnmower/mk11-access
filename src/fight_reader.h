// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>

#include "fight_cues.h"

// Reads the fighters out of the game. Structures and evidence: "Fighters" in docs/engine-findings.md.
namespace mka {

struct FightRead {
    FightView view;
    uint32_t round = 0, flags = 0;      // for the log; flag 4 is needed for a hit to count
    uintptr_t fighter[2] = {};
    float health[2] = {-1, -1};         // part of the full bar; below 0 when it made no sense
    float full_health[2] = {};          // in the game's own measure
    float meter[2] = {-1, -1};          // which of the two meters is not known; for the log only
    bool present() const { return fighter[0] && fighter[1]; }
};

// Which of the two fighters is played on this computer, from their controller slots.
struct Sides {
    int slot[2] = {-1, -1};          // 0 to 7 a real controller, 8 to 11 one of the online ones, -1 none
    bool here[2] = {false, false};   // leads to a real controller
    int mine() const { return here[0] == here[1] ? 0 : here[0] ? 1 : 2; }  // 0: cannot be told apart
    bool online() const { return mine() && slot[2 - mine()] >= 8; }        // the other one plays elsewhere
    bool operator==(const Sides&) const = default;
};
Sides read_sides();
FightRead read_fight();
std::string describe(const FightRead& read);

}
