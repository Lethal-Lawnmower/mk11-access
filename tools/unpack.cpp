// SPDX-License-Identifier: GPL-3.0-only
// Unpacks Mortal Kombat 11 packages (UE3 with Oodle blocks) into plain package images. From Injustice Access.
// unpack.exe OO2CORE_DLL OUT_DIR FILE... ; the game's own oo2core_5_win64.dll does the work.
// Summary: at 0x68 the number of sections. Each: u32 name length, name, u64 image offset, image size, file offset, packed size,
// u32 chunk count, then per chunk the same four u64. "..._BulkData" (pictures, sounds) is left out; its place stays empty.
// A chunk is magic, 0, u64 block size, u64 packed size, u64 size, then u64 packed and u64 size per block.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
using Decompress = int64_t (*)(const void*, int64_t, void*, int64_t, int, int, int, void*, int64_t, void*, void*, void*, int64_t, int);
template <typename T> T get(const std::vector<char>& d, size_t at) { T v{}; if (at + sizeof v <= d.size()) std::memcpy(&v, &d[at], sizeof v); return v; }
static bool chunk(Decompress oodle, const std::vector<char>& d, size_t at, std::vector<char>& out, size_t to) {
    if (get<uint32_t>(d, at) != 0x9E2A83C1) return false;
    const uint64_t block = get<uint64_t>(d, at + 8), size = get<uint64_t>(d, at + 24);
    if (!block || size > 1ull << 31) return false;
    const size_t count = (size + block - 1) / block;
    if (out.size() < to + size) out.resize(to + size);
    size_t in = at + 32 + 16 * count;
    for (size_t i = 0; i < count; ++i) {
        const auto packed = get<uint64_t>(d, at + 32 + 16 * i), plain = get<uint64_t>(d, at + 40 + 16 * i);
        if (in + packed > d.size() || to + plain > out.size()) return false;
        if (packed == plain) std::memcpy(&out[to], &d[in], plain);
        else if (oodle(&d[in], packed, &out[to], plain, 1, 0, 0, nullptr, 0, nullptr, nullptr, nullptr, 0, 3) != (int64_t)plain) return false;
        in += packed; to += plain;
    }
    return true;
}
int main(int argc, char** argv) {
    if (argc < 4) return 2;
    const HMODULE module = LoadLibraryA(argv[1]);
    const auto oodle = module ? (Decompress)(void*)GetProcAddress(module, "OodleLZ_Decompress") : nullptr;
    if (!oodle) { std::puts("cannot load the Oodle library"); return 2; }
    int bad = 0;
    for (int f = 3; f < argc; ++f) {
        std::ifstream in(argv[f], std::ios::binary);
        std::vector<char> d((std::istreambuf_iterator<char>(in)), {});
        std::vector<char> out;
        const uint32_t sections = get<uint32_t>(d, 0x68);
        bool ok = get<uint32_t>(d, 0) == 0x9E2A83C1 && sections && sections < 64;
        size_t at = 0x6C;
        if (ok) out.assign(d.begin(), d.begin() + std::min<size_t>(0x400, d.size()));
        for (uint32_t s = 0; ok && s < sections; ++s) {
            const uint32_t letters = get<uint32_t>(d, at);
            if (letters > 200 || at + letters + 40 > d.size()) { ok = false; break; }
            const std::string section(&d[at + 4], letters ? letters - 1 : 0);
            at += 4 + letters + 32;
            const uint32_t chunks = get<uint32_t>(d, at); at += 4;
            for (uint32_t i = 0; ok && i < chunks; ++i, at += 32)
                if (section.find("BulkData") == std::string::npos) ok = chunk(oodle, d, get<uint64_t>(d, at + 16), out, get<uint64_t>(d, at));
        }
        const std::string path = argv[f], name = path.substr(path.find_last_of("/\\") + 1);
        if (ok) std::ofstream(std::string(argv[2]) + "/" + name, std::ios::binary).write(out.data(), out.size());
        else ++bad;
        std::printf("%s %zu %s %zu\n", name.c_str(), d.size(), ok ? "->" : "FAILED", out.size());
    }
    return bad != 0;
}
