// SPDX-License-Identifier: GPL-3.0-only
// The Krypt part of the mod against a stand-in for the game's memory, with the real map and 3D sound but no sound device.
// Put it beside a copy of the game's folders: PLACE\Binaries\Retail\krypt_live_test.exe with oo2core_5_win64.dll, PLACE\Asset.
// Usage (Wine or Windows): krypt_live_test.exe FOLDER_OF_PHONON
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "audio.h"
#include "build.h"
#include "krypt/krypt.h"
#include "krypt/spatial_sound.h"
#include "log.h"
#include "memory.h"
#include "speech.h"

static std::vector<std::string> g_said;
static bool g_wall = false;
static int g_rays = 0;
static uint8_t ray(const float*, const float*, uint32_t flags) { ++g_rays; return flags == 0 && g_wall; }

static std::vector<std::vector<uint8_t>*> g_blocks;
static uint8_t* block(size_t size) { g_blocks.push_back(new std::vector<uint8_t>(size)); return g_blocks.back()->data(); }
template <typename T> static void put(uint8_t* at, size_t offset, T v) { std::memcpy(at + offset, &v, sizeof v); }

static mka::Build g_fake = {"stand-in", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
namespace mka {
bool read_bytes(uintptr_t address, void* out, size_t size) {
    SIZE_T done = 0;
    return address >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, size, &done) && done == size;
}
uintptr_t read_pointer(uintptr_t address) { uintptr_t v = 0; return read_bytes(address, &v, 8) ? v : 0; }
uintptr_t game_slide() { return 0; }
const Build* build() { return &g_fake; }
namespace speech { void say(const std::string& text, bool) { g_said.push_back(text); std::printf("  says: %s\n", text.c_str()); } }
namespace audio { void play(std::vector<float>) {} void set_stream(bool (*)(float*)) {} void wake() {} }
}

static uint8_t *g_names, *g_krypt_class;
static uint32_t name(const char* text) {
    static uint32_t count = 0;
    uint8_t* const entry = block(200);
    std::strcpy(reinterpret_cast<char*>(entry + 0x10), text);
    put(g_names, ++count * 8, entry);
    return count;
}
static uint8_t* thing(const char* fixed, uint32_t number, const char* asset_name, float x, float y, float z, uint32_t actor_flags = 0, uint8_t opened = 0) {
    uint8_t *const actor = block(0x400), *const component = block(0x600), *const other = block(0x100), *const asset = block(0x700), *const list = block(16), *const derived = block(0x100);
    put(derived, 0x70, g_krypt_class);
    put(other, 0x60, block(0x100));
    put(component, 0x60, derived);
    put(list, 0, other), put(list, 8, component);
    put(actor, 0x78, list), put(actor, 0x80, 2), put(actor, 0xD8, actor_flags), put(actor, 0x118, x), put(actor, 0x11C, y), put(actor, 0x120, z);
    put(component, 0xA8, asset), put(component, 0x148, uint8_t{1}), put(component, 0x1D8, name(fixed)), put(component, 0x1DC, number), put(component, 0x2E0, opened), put(component, 0x520, 1);
    put(asset, 0x80, name(asset_name));
    return actor;
}

int wmain(int count, wchar_t** argv) {
    if (count < 2) return 2;
    int failed = 0;
    const auto check = [&](bool ok, const char* what) { std::printf("%s %s\n", ok ? "ok  " : "FAIL", what); failed += !ok; };
    mka::log_open(L"krypt-live-test.log");
    g_names = block(8000);
    g_krypt_class = block(0x100);
    uint8_t *const globals = block(0x100), *const manager = block(0x2000), *const player = block(0x1000), *const body = block(0x400), *const camera = block(0x400), *const actors = block(0x100);
    const auto at = [&](size_t offset) { return reinterpret_cast<uintptr_t>(globals + offset); };
    put(globals, 0, uintptr_t{0}), put(globals, 8, uint8_t{1}), put(globals, 0x10, g_names), put(globals, 0x18, g_krypt_class), put(globals, 0x20, globals);
    g_fake.krypt = at(0), g_fake.krypt_ready = at(8), g_fake.names = at(0x10), g_fake.krypt_component = at(0x18), g_fake.ray_query = at(0x20), g_fake.krypt_ray = reinterpret_cast<uintptr_t>(&ray);
    put(player, 0x20, body), put(player, 0x558, 1), put(player, 0x31C, uint8_t{1});
    put(manager, 0xCE8, camera);
    put(body, 0x118, 827.0f), put(body, 0x11C, 535.0f), put(body, 0x120, 10.0f);
    put(actors, 0, thing("Level..Actor", 5, "Krypt_Chest_01", 1100, 535, 10));
    put(actors, 8, thing("Level..Actor", 6, "Krypt_Chest_02", 1000, 300, 10, 0, 1));
    put(actors, 16, thing("Level..Actor", 7, "Krypt_Chest_02", 1000, 300, 10, 8));
    uint8_t* const gone = block(0x400);
    put(gone, 0x78, uintptr_t{0x1234567890}), put(gone, 0x80, 3);
    put(actors, 24, gone);
    put(manager, 0, actors), put(manager, 8, 4), put(manager, 12, 32);

    mka::krypt::start(argv[1]);
    mka::krypt::set_options({});
    uint32_t now = 0;
    const auto frames = [&](int n) { for (int i = 0; i < n; ++i) { mka::krypt::player_updated(reinterpret_cast<uintptr_t>(player), true); now = GetTickCount(); mka::krypt::tick(now, false); Sleep(5); } };
    frames(5);
    check(!mka::krypt::may_navigate() && !g_rays, "outside the Krypt: nothing");
    put(globals, 0, manager);
    frames(5);
    check(mka::krypt::may_navigate(), "inside");
    mka::krypt::list(true, now);
    check(!g_said.empty() && g_said.back().find("being made") != std::string::npos, "says that the map is not ready yet");
    mka::krypt::list(false, now);
    const DWORD begin = GetTickCount();
    for (int i = 0; i < 6000 && !g_rays; ++i) frames(1);
    std::printf("map ready after %lu ms, %d rays\n", GetTickCount() - begin, g_rays);
    check(g_rays > 0, "map loaded, doors are asked for");
    mka::krypt::list(true, now);
    frames(200);
    check(g_said.back().rfind("Chests: Chest, 3 metres, ahead, 1 of 1", 0) == 0, "only the closed, visible chest, at the right place");
    put(camera, 0x304, 0x4000);  // a quarter to the right
    frames(3);
    mka::krypt::move(mka::krypt::ListMove::Right);
    check(g_said.back().find("left") != std::string::npos, "the direction follows the camera");
    mka::krypt::choose(now);
    mka::krypt::list(false, now);
    frames(100);
    float out[2 * mka::krypt::spatial::kFrames] = {};
    double left = 0, right = 0;
    for (int b = 0; b < 100; ++b) {
        std::memset(out, 0, sizeof out);
        mka::krypt::spatial::render(out);
        for (int i = 0; i < mka::krypt::spatial::kFrames; ++i) left += out[2 * i] * out[2 * i], right += out[2 * i + 1] * out[2 * i + 1];
    }
    std::printf("left %.1f, right %.1f\n", left, right);
    check(left > 1.5 * right && left > 0, "the way is heard from the left");
    put(manager, 0x938, *reinterpret_cast<uintptr_t*>(actors));
    frames(5);
    check(g_said.back().rfind("Arrived, Chest", 0) == 0, "the offered chest is the goal");
    g_wall = true;
    frames(200);
    mka::krypt::list(true, now);
    for (int i = 0; i < 2; ++i) mka::krypt::move(mka::krypt::ListMove::Down);
    frames(200);
    mka::krypt::move(mka::krypt::ListMove::Down);
    mka::krypt::move(mka::krypt::ListMove::Down);
    for (int i = 0; i < 25; ++i) mka::krypt::move(mka::krypt::ListMove::Right);
    bool closed = false;
    for (const std::string& s : g_said) closed |= s.find("way closed: ") != std::string::npos;
    check(closed, "with every door shut, far places are behind one");
    mka::krypt::list(false, now);
    put(player, 0x558, 9);
    frames(3);
    check(!mka::krypt::may_navigate(), "not in the inventory");
    put(manager, 0, uintptr_t{0xDEAD000000}), put(player, 0x20, uintptr_t{0xDEAD0000});
    frames(5);
    check(true, "bad pointers do no harm");
    std::printf("%d failed\n", failed);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), failed);  // the worker never ends
    return failed;
}
