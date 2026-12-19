// SPDX-License-Identifier: GPL-3.0-only
// 3D sound for the Krypt with Steam Audio (phonon.dll): direction through a head-related transfer function, distance,
// and walls that muffle. Positions are the game's, in centimetres.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "walk_map.h"

namespace mka::krypt::spatial {

constexpr int kFrames = 441;  // 10 ms, one block of audio.cpp

// Loads the library. False, with a line in the log, if it is missing or refuses.
bool start(const std::wstring& folder);
bool ready();
// The fixed walls, nine floats for each triangle. Takes a moment: not for the game's thread. None: forgets them.
bool set_walls(const std::vector<float>& triangles);
// Ears at `at`; `yaw` in radians, the way the camera looks.
void set_listener(Spot at, float yaw);

struct Sound {
    std::vector<float> samples;   // one channel
    Spot at;
    float volume = 1;             // 0 to 1
    float near_to = 200;          // full volume up to here; half at twice the distance
    bool muffled = true;          // quieter and duller behind walls
};
// False if too many are playing.
bool play(Sound sound);
void stop();
// Adds kFrames stereo frames to `out`. False when nothing is playing.
bool render(float* out);

}  // namespace mka::krypt::spatial
