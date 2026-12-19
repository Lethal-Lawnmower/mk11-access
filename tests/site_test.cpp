// SPDX-License-Identifier: GPL-3.0-only
// Maps the game's program file without running any of it, compares the first bytes
// of every hook site and lets MinHook build its trampolines there.
// Usage (Wine or Windows): site_test.exe PATH\MK11.exe < sites.txt
// sites.txt: one "name address bytes..." per line, made by run_site_test.sh.
#include <windows.h>
#include <MinHook.h>

#include <cstdint>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

static void detour() {}

int wmain(int, wchar_t** argv) {
    const HMODULE game = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!game) { std::printf("FAIL the game could not be mapped, error %lu\n", GetLastError()); return 1; }
    const auto base = reinterpret_cast<uintptr_t>(game);
    const auto* const header = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    std::printf("link time %08lX, size %08lX, mapped at %p\n", header->FileHeader.TimeDateStamp, header->OptionalHeader.SizeOfImage, (void*)base);
    MH_Initialize();
    int failed = 0, count = 0;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream in(line);
        std::string name, byte;
        uintptr_t address = 0;
        in >> name >> std::hex >> address;
        if (name.empty()) continue;
        const auto* at = reinterpret_cast<const uint8_t*>(base + address);
        bool match = true;
        while (in >> byte) match = *at++ == std::stoul(byte, nullptr, 16) && match;
        void* original = nullptr;
        const MH_STATUS made = MH_CreateHook(reinterpret_cast<void*>(base + address), (void*)detour, &original);
        const MH_STATUS on = made == MH_OK ? MH_EnableHook(reinterpret_cast<void*>(base + address)) : made;
        const bool ok = match && on == MH_OK;
        std::printf("%s %s: bytes %s, hook %s\n", ok ? "ok  " : "FAIL", name.c_str(), match ? "match" : "differ", MH_StatusToString(on));
        failed += !ok;
        ++count;
    }
    std::printf("%d sites, %d failed\n", count, failed);
    return failed || !count;
}
