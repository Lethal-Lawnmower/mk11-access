// SPDX-License-Identifier: GPL-3.0-only
#include "map_file.h"

#include <windows.h>

#include <array>
#include <fstream>

#include "../log.h"

namespace mka::krypt {
namespace {

namespace fs = std::filesystem;
constexpr const wchar_t* kPackages[] = {L"BGND_Krypt_ShangTsungIsland.xxx", L"Krypt_STI_GorosLair_Streamable.xxx"};

fs::path package_path(const fs::path& program, int i) { return program.parent_path().parent_path() / L"Asset" / kPackages[i]; }

// Size and time of both packages: another version of the game needs another map.
using Mark4 = std::array<int64_t, 4>;
bool sources(const fs::path& program, Mark4& out) {
    for (int i = 0; i < 2; ++i) {
        std::error_code error;
        const fs::path path = package_path(program, i);
        out[2 * i] = static_cast<int64_t>(fs::file_size(path, error));
        if (error) { log_write("Krypt map: package %d is missing", i + 1); return false; }
        out[2 * i + 1] = fs::last_write_time(path, error).time_since_epoch().count();
        if (error) return false;
    }
    return true;
}

bool open_fitting(const fs::path& program, const fs::path& file, std::ifstream& in) {
    Mark4 wanted, found = {};
    if (!sources(program, wanted)) return false;
    in.open(file, std::ios::binary);
    return in.read(reinterpret_cast<char*>(found.data()), sizeof found) && found == wanted;
}

std::vector<uint8_t> read_package(const fs::path& path, Decompress oodle) {
    std::vector<uint8_t> packed;
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return {};
    packed.resize(static_cast<size_t>(in.tellg()));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(packed.data()), static_cast<std::streamsize>(packed.size()))) return {};
    return unpack_package(packed, oodle);
}

}  // namespace

bool ensure_map_file(const fs::path& program, const fs::path& file, bool again) {
    if (!again) {
        std::ifstream in;
        if (open_fitting(program, file, in) && KryptMap::made_like_this(in)) return true;
    }
    Mark4 mark;
    if (!sources(program, mark)) return false;
    const DWORD begin = GetTickCount();
    const HMODULE dll = LoadLibraryW((program / L"oo2core_5_win64.dll").c_str());
    const auto oodle = dll ? reinterpret_cast<Decompress>(reinterpret_cast<void*>(GetProcAddress(dll, "OodleLZ_Decompress"))) : nullptr;
    if (!oodle) { log_write("Krypt map: the game's unpacking library was not found"); return false; }
    KryptMap map;
    {
        const Package island(read_package(package_path(program, 0), oodle)), lair(read_package(package_path(program, 1), oodle));
        log_write("Krypt map: %d and %d objects read in %lu ms", island.good() ? island.count() : -1, lair.good() ? lair.count() : -1, GetTickCount() - begin);
        if (!map.build(island, lair)) { log_write("Krypt map: could not be made"); return false; }
    }
    fs::path fresh = file;
    fresh += L".new";
    {
        std::ofstream out(fresh, std::ios::binary);
        out.write(reinterpret_cast<const char*>(mark.data()), sizeof mark);
        if (!map.save(out) || !out.flush()) { log_write("Krypt map: could not be saved"); return false; }
    }
    if (!MoveFileExW(fresh.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) { log_write("Krypt map: could not be saved, error %lu", GetLastError()); return false; }
    log_write("Krypt map: made in %lu ms, %d places, %u barriers", GetTickCount() - begin, map.walk.size(), static_cast<unsigned>(map.walk.barriers().size()));
    return true;
}

bool load_map_file(const fs::path& program, const fs::path& file, KryptMap& map) {
    std::ifstream in;
    if (open_fitting(program, file, in) && map.load(in)) return true;
    in.close();
    log_write("Krypt map: the saved one cannot be read, making it again");
    return ensure_map_file(program, file, true) && open_fitting(program, file, in) && map.load(in);
}

}  // namespace mka::krypt
