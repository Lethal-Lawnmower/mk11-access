// SPDX-License-Identifier: GPL-3.0-only
// Steam Audio without a sound device: sides, front and back, distance and walls. Usage (Wine or Windows): spatial_test.exe FOLDER_OF_PHONON
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <string>

#include "krypt/spatial_sound.h"
#include "log.h"
#include "tones.h"

using namespace mka::krypt;

struct Heard { double left = 0, right = 0; double all() const { return left + right; } };
static Heard hear(Spot at, float yaw, bool muffled = true) {
    spatial::set_listener({0, 0, 160}, yaw);
    spatial::Sound sound;
    for (int i = 0; i < mka::kSampleRate / 5; ++i) sound.samples.push_back(std::sin(i * 0.09f) * 0.3f + (i * 7919 % 1000 / 1000.0f - 0.5f) * 0.3f);
    sound.at = at;
    sound.muffled = muffled;
    spatial::play(std::move(sound));
    Heard h;
    for (int blocks = 0; blocks < 100; ++blocks) {
        float out[2 * spatial::kFrames] = {};
        if (!spatial::render(out)) return h;
        for (int i = 0; i < spatial::kFrames; ++i) h.left += out[2 * i] * out[2 * i], h.right += out[2 * i + 1] * out[2 * i + 1];
    }
    std::printf("never ends\n");
    return h;
}

int wmain(int, wchar_t** argv) {
    int failed = 0;
    const auto check = [&](bool ok, const char* what) { std::printf("%s %s\n", ok ? "ok  " : "FAIL", what); failed += !ok; };
    mka::log_open(L"spatial-test.log");
    check(spatial::start(argv[1]), "library");
    if (failed) return 1;
    const float quarter = 3.14159265f / 2;
    const Heard right = hear({0, 300, 160}, 0), left = hear({0, -300, 160}, 0), front = hear({300, 0, 160}, 0), back = hear({-300, 0, 160}, 0), distance = hear({3000, 0, 160}, 0);
    check(right.right > 2 * right.left, "y is right at yaw 0");
    check(left.left > 2 * left.right, "minus y is left");
    check(std::fabs(front.left / front.right - 1) < 0.3, "ahead is in the middle");
    check(std::fabs(front.all() / back.all() - 1) > 0.02, "behind differs from ahead");
    check(distance.all() < front.all() / 10, "distance is quieter");
    const Heard turned = hear({300, 0, 160}, quarter);
    check(turned.left > 2 * turned.right, "after turning right, what was ahead is left");
    check(spatial::set_walls({150, -500, -500, 150, 500, -500, 150, 0, 900}), "walls");
    const Heard behind = hear({300, 0, 160}, 0), beside = hear({0, 300, 160}, 0), through = hear({300, 0, 160}, 0, false);
    std::printf("open %.3f, behind the wall %.3f\n", front.all(), behind.all());
    check(behind.all() < front.all() / 3 && behind.all() > 0, "a wall muffles");
    check(std::fabs(beside.all() / right.all() - 1) < 0.01, "a sound beside the wall stays");
    check(std::fabs(through.all() / front.all() - 1) < 0.01, "the way sound ignores walls");
    std::vector<float> many;
    for (int i = 0; i < 400000; ++i) for (int k = 0; k < 9; ++k) many.push_back(static_cast<float>((i * 37 % 2000) * 10 + (k * 50) % 170));
    DWORD t = GetTickCount();
    spatial::set_walls(many);
    std::printf("400000 triangles: %lu ms\n", GetTickCount() - t);
    for (int i = 0; i < 12; ++i) { spatial::Sound s; s.samples.assign(mka::kSampleRate, 0.1f); s.at = {float(i * 100), 200, 100}; spatial::play(std::move(s)); }
    t = GetTickCount();
    for (int i = 0; i < 100; ++i) { float out[2 * spatial::kFrames] = {}; spatial::render(out); }
    std::printf("12 sounds for one second: %lu ms\n", GetTickCount() - t);
    return failed;
}
