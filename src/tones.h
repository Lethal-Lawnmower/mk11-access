// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <vector>

#include "fight_cues.h"

// Makes the sound of each cue. All sounds are computed here; no audio file is used.
namespace mka {

constexpr int kSampleRate = 44100;
// Interleaved stereo samples between -1 and 1.
std::vector<float> make_tone(Cue cue, float pan, float volume, float pitch);

}
