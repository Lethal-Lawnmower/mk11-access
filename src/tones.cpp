// SPDX-License-Identifier: GPL-3.0-only
#include "tones.h"

#include <algorithm>
#include <cmath>

namespace mka {
namespace {

// One part of a cue: a note that glides from one frequency to another.
struct Note { float from, to, start_ms, length_ms, harmonics, loudness; };

// The hit sounds follow the height of the attack: high, middle and low pitch.
// An overhead falls from high to low, as the attack does.
const std::vector<Note>& notes(Cue cue) {
    static const std::vector<Note> kDistance = {{800, 800, 0, 80, 0.0f, 0.7f}};
    static const std::vector<Note> kSide = {{520, 520, 0, 60, 0.2f, 0.8f}, {780, 780, 70, 80, 0.2f, 0.8f}};
    static const std::vector<Note> kOwnWall = {{150, 110, 0, 190, 0.6f, 1.0f}};
    static const std::vector<Note> kOtherWall = {{300, 300, 0, 60, 0.5f, 0.7f}, {300, 300, 90, 60, 0.5f, 0.7f}};
    static const std::vector<Note> kHigh = {{1500, 1500, 0, 90, 0.1f, 0.6f}};
    static const std::vector<Note> kMid = {{650, 650, 0, 90, 0.2f, 0.8f}};
    static const std::vector<Note> kLow = {{230, 230, 0, 130, 0.5f, 1.0f}};
    static const std::vector<Note> kOverhead = {{1700, 350, 0, 190, 0.1f, 0.7f}};
    static const std::vector<Note> kThrow = {{420, 420, 0, 45, 0.6f, 0.7f}, {420, 420, 60, 45, 0.6f, 0.7f}, {420, 420, 120, 45, 0.6f, 0.7f}};
    static const std::vector<Note> kUnblockable = {{900, 900, 0, 220, 0.9f, 0.6f}, {955, 955, 0, 220, 0.9f, 0.6f}};
    // Rises where the overhead falls, and ends in a high ping that no other cue has.
    static const std::vector<Note> kArenaObject = {{400, 1300, 0, 110, 0.3f, 0.8f}, {2200, 2200, 115, 110, 0.1f, 0.6f}};
    switch (cue) {
        case Cue::Distance: return kDistance;
        case Cue::SideSwitch: return kSide;
        case Cue::OwnWall: return kOwnWall;
        case Cue::OtherWall: return kOtherWall;
        case Cue::High: return kHigh;
        case Cue::Mid: return kMid;
        case Cue::Low: return kLow;
        case Cue::Overhead: return kOverhead;
        case Cue::Throw: return kThrow;
        case Cue::ArenaObject: return kArenaObject;
        case Cue::Unblockable: break;
    }
    return kUnblockable;
}

}  // namespace

std::vector<float> make_tone(Cue cue, float pan, float volume, float pitch) {
    constexpr float kPi = 3.14159265f, kEdgeMs = 5, kMaster = 0.45f;
    float length = 0;
    for (const Note& note : notes(cue)) length = std::max(length, note.start_ms + note.length_ms);
    std::vector<float> out(2 * static_cast<size_t>(length * kSampleRate / 1000 + 1));
    const float angle = (std::clamp(pan, -1.0f, 1.0f) + 1) * kPi / 4;
    const float left = std::cos(angle), right = std::sin(angle);
    for (const Note& note : notes(cue)) {
        float phase = 0;
        const size_t first = static_cast<size_t>(note.start_ms * kSampleRate / 1000);
        const size_t count = static_cast<size_t>(note.length_ms * kSampleRate / 1000);
        for (size_t i = 0; i < count && 2 * (first + i) + 1 < out.size(); ++i) {
            const float t = static_cast<float>(i) / count, ms = i * 1000.0f / kSampleRate;
            phase += 2 * kPi * pitch * (note.from + (note.to - note.from) * t) / kSampleRate;
            const float wave = (std::sin(phase) + note.harmonics * (std::sin(2 * phase) / 2 + std::sin(3 * phase) / 3)) / (1 + note.harmonics * 0.6f);
            // Soft start and end, so nothing clicks; fades over its length.
            const float edge = std::min({1.0f, ms / kEdgeMs, (note.length_ms - ms) / kEdgeMs});
            const float sample = wave * edge * (1 - 0.6f * t) * note.loudness * std::clamp(volume, 0.0f, 1.0f) * kMaster;
            out[2 * (first + i)] += sample * left;
            out[2 * (first + i) + 1] += sample * right;
        }
    }
    for (float& sample : out) sample = std::clamp(sample, -1.0f, 1.0f);
    return out;
}

}  // namespace mka
