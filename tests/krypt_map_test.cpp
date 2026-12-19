// SPDX-License-Identifier: GPL-3.0-only
// Makes the Krypt's map from an installed game, as the mod does, and loads it. The game is not run or changed.
// Usage (Wine or Windows): krypt_map_test.exe GAME_DIR\Binaries\Retail FILE_TO_WRITE
#include <windows.h>

#include <cstdio>

#include "krypt/map_file.h"
#include "log.h"

int wmain(int count, wchar_t** argv) {
    if (count < 3) return 2;
    mka::log_open(L"krypt-map-test.log");
    const DWORD begin = GetTickCount();
    if (!mka::krypt::ensure_map_file(argv[1], argv[2])) { std::printf("FAIL no map\n"); return 1; }
    const DWORD made = GetTickCount();
    mka::krypt::KryptMap map;
    const bool loaded = mka::krypt::load_map_file(argv[1], argv[2], map);
    std::printf("%s made in %lu ms, loaded in %lu ms, %d places, %u wall triangles\n", loaded ? "ok  " : "FAIL", made - begin, GetTickCount() - made, map.walk.size(), static_cast<unsigned>(map.walls.size() / 9));
    return !loaded;
}
