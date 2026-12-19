// SPDX-License-Identifier: GPL-3.0-only
// The map on disk: made once from the installed game and kept beside the mod. It is game data and never leaves the computer.
#pragma once
#include <filesystem>

#include "krypt_map.h"

namespace mka::krypt {

// `program` is the folder of the game's program. True if a fitting map is there now.
bool ensure_map_file(const std::filesystem::path& program, const std::filesystem::path& file, bool again = false);
bool load_map_file(const std::filesystem::path& program, const std::filesystem::path& file, KryptMap& map);

}  // namespace mka::krypt
