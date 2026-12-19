// SPDX-License-Identifier: GPL-3.0-only
// The sounds of the Krypt's navigation and objects. Computed here, unless a recording was given for one.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "kinds.h"

namespace mka::krypt {

// One channel at kSampleRate, between -1 and 1.
std::vector<float> make_noise(Noise noise, float pitch);

// Name of the file that replaces a sound, without ".wav".
const char* noise_file(Noise noise);
// A .wav file as one channel at kSampleRate, at most three seconds. Empty if it cannot be used.
std::vector<float> read_wav(const std::vector<uint8_t>& file);
void set_recording(Noise noise, std::vector<float> samples);

}  // namespace mka::krypt
