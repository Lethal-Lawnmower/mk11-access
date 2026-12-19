// SPDX-License-Identifier: GPL-3.0-only
#include "noises.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include "../tones.h"

namespace mka::krypt {
namespace {

// A note that glides, with overtones, and a breath of noise at its start. The ear finds the direction of a sound by its
// high parts, so every sound here has some.
struct Note { float from, to, start_ms, length_ms, overtones, breath, loudness; };

const std::vector<Note>& notes(Noise noise) {
    static const std::vector<Note> kNotes[] = {
        {{1050, 1050, 0, 70, 0.5f, 0.5f, 0.8f}, {1575, 1575, 45, 80, 0.4f, 0.2f, 0.7f}},                       // Beacon: two bright notes, the way is ahead
        {{800, 800, 0, 90, 0.6f, 0.6f, 0.8f}},                                                                // BeaconSide
        {{380, 330, 0, 120, 0.8f, 0.5f, 0.9f}},                                                               // BeaconBehind: low
        {{700, 700, 0, 90, 0.4f, 0.3f, 0.7f}, {1050, 1050, 90, 90, 0.4f, 0.2f, 0.7f}, {1400, 1400, 180, 200, 0.4f, 0.1f, 0.7f}},  // Arrived
        {{320, 300, 0, 50, 0.9f, 1.0f, 0.9f}, {480, 470, 70, 110, 0.7f, 0.3f, 0.6f}},                          // Chest: a wooden knock
        {{1900, 2300, 0, 260, 0.2f, 0.15f, 0.5f}, {2850, 3100, 60, 240, 0.1f, 0.1f, 0.3f}},                    // Spire: a glassy shimmer
        {{1250, 1250, 0, 60, 0.9f, 0.6f, 0.6f}, {1660, 1660, 80, 140, 0.9f, 0.2f, 0.5f}},                      // KeyObject: metal
        {{170, 140, 0, 160, 1.0f, 0.7f, 1.0f}},                                                               // Door: a low thud
        {{620, 420, 0, 60, 0.6f, 1.0f, 0.6f}},                                                                // Breakable: a short crackle
        {{520, 520, 0, 120, 0.5f, 0.2f, 0.6f}, {660, 660, 60, 160, 0.5f, 0.1f, 0.6f}},                         // Service
        {{900, 300, 0, 170, 1.0f, 1.0f, 0.9f}},                                                               // Hazard: a blade going down
    };
    static_assert(std::size(kNotes) == static_cast<size_t>(Noise::kCount));
    return kNotes[static_cast<size_t>(noise)];
}

std::mutex g_mutex;  // guards g_recordings
std::vector<float> g_recordings[static_cast<size_t>(Noise::kCount)];

// Read `step` times as fast.
std::vector<float> stretched(const std::vector<float>& in, double step) {
    std::vector<float> out(static_cast<size_t>(in.size() / step));
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = i * step;
        const size_t k = std::min(static_cast<size_t>(at), in.size() - 1);
        const float next = k + 1 < in.size() ? in[k + 1] : 0;
        out[i] = in[k] + (next - in[k]) * static_cast<float>(at - k);
    }
    return out;
}

}  // namespace

const char* noise_file(Noise noise) {
    static constexpr const char* kNames[] = {"way-ahead", "way-side", "way-behind", "arrived", "chest", "soul-spire", "key-object", "door", "breakable", "service", "danger"};
    static_assert(std::size(kNames) == static_cast<size_t>(Noise::kCount));
    return kNames[static_cast<size_t>(noise)];
}

std::vector<float> read_wav(const std::vector<uint8_t>& d) {
    const auto u16 = [&](size_t at) { return static_cast<uint32_t>(d[at] | d[at + 1] << 8); };
    const auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    if (d.size() < 12 || std::memcmp(&d[0], "RIFF", 4) || std::memcmp(&d[8], "WAVE", 4)) return {};
    uint32_t kind = 0, channels = 0, rate = 0, bits = 0;
    for (size_t at = 12; at + 8 <= d.size();) {
        const size_t body = at + 8, size = std::min<size_t>(u32(at + 4), d.size() - body);
        if (!std::memcmp(&d[at], "fmt ", 4) && size >= 16) {
            kind = u16(body), channels = u16(body + 2), rate = u32(body + 4), bits = u16(body + 14);
            if (kind == 0xFFFE && size >= 26) kind = u16(body + 24);
        } else if (!std::memcmp(&d[at], "data", 4)) {
            const bool whole = kind == 1 && (bits == 16 || bits == 24 || bits == 32), real = kind == 3 && bits == 32;
            if ((!whole && !real) || channels < 1 || channels > 8 || rate < 8000 || rate > 192000) return {};
            const size_t step = bits / 8, frames = std::min<size_t>(size / (step * channels), size_t{3} * rate);
            std::vector<float> out(frames);
            for (size_t i = 0; i < frames; ++i)
                for (uint32_t c = 0; c < channels; ++c) {
                    const size_t p = body + (i * channels + c) * step;
                    float v;
                    if (real) {
                        std::memcpy(&v, &d[p], 4);
                        if (!std::isfinite(v)) v = 0;
                    } else {
                        uint32_t raw = 0;
                        for (size_t b = 0; b < step; ++b) raw |= static_cast<uint32_t>(d[p + b]) << (8 * (4 - step + b));
                        v = static_cast<float>(static_cast<int32_t>(raw) / 2147483648.0);
                    }
                    out[i] += std::clamp(v, -1.0f, 1.0f) / channels;
                }
            return out.empty() || rate == kSampleRate ? out : stretched(out, static_cast<double>(rate) / kSampleRate);
        }
        at = body + size + (size & 1);
    }
    return {};
}

void set_recording(Noise noise, std::vector<float> samples) {
    std::lock_guard lock(g_mutex);
    g_recordings[static_cast<size_t>(noise)] = std::move(samples);
}

std::vector<float> make_noise(Noise noise, float pitch) {
    {
        std::lock_guard lock(g_mutex);
        const std::vector<float>& recording = g_recordings[static_cast<size_t>(noise)];
        if (!recording.empty()) return pitch == 1 ? recording : stretched(recording, pitch);
    }
    constexpr float kTurn = 2 * 3.14159265f, kMaster = 0.5f;
    float length = 0;
    for (const Note& n : notes(noise)) length = std::max(length, n.start_ms + n.length_ms);
    std::vector<float> out(static_cast<size_t>(length * kSampleRate / 1000 + 1));
    uint32_t random = 1;
    for (const Note& n : notes(noise)) {
        const size_t first = static_cast<size_t>(n.start_ms * kSampleRate / 1000), count = static_cast<size_t>(n.length_ms * kSampleRate / 1000);
        float phase = 0;
        for (size_t i = 0; i < count && first + i < out.size(); ++i) {
            const float t = static_cast<float>(i) / count, ms = i * 1000.0f / kSampleRate;
            phase += kTurn * pitch * (n.from + (n.to - n.from) * t) / kSampleRate;
            random = random * 1664525 + 1013904223;
            const float breath = (static_cast<float>(random >> 16) / 32768.0f - 1) * n.breath * std::exp(-ms / 18);
            const float tone = (std::sin(phase) + n.overtones * (std::sin(2 * phase) / 2 + std::sin(3 * phase) / 3 + std::sin(5 * phase) / 5)) / (1 + n.overtones * 0.7f);
            const float edge = std::min({1.0f, ms / 2, (n.length_ms - ms) / 8});
            out[first + i] += (tone + breath) * edge * (1 - t) * n.loudness * kMaster;
        }
    }
    for (float& v : out) v = std::clamp(v, -1.0f, 1.0f);
    return out;
}

}  // namespace mka::krypt
