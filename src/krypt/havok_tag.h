// SPDX-License-Identifier: GPL-3.0-only
// Reads the collision shapes of the game: Havok 2018 tag files ("TAG0"), which describe their own types.
// The same as tools/havok_tag.py.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mka::krypt {

// Triangles of the first shape in the file, nine floats each, in metres. Empty if it cannot be read.
std::vector<float> shape_triangles(const uint8_t* data, size_t size);

}  // namespace mka::krypt
