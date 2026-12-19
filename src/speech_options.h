// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace mka {

// What the player wants to hear in a fight. 
struct SpeechOptions {
    bool fight_messages = true;  // "Wakeup Attack", "First Hit" and the like
    int player = 1;              // 1 left, 2 right
    bool meter = true;           // own meters filling up, and either Fatal Blow being ready
    bool combos = true;          // hit count and damage when a combo ends
    bool health_steps = false;   // health in words at every quarter of a bar
    bool position = true;        // where the opponent stands, on the speech button
};

}
