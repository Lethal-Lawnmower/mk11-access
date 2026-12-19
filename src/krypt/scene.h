// SPDX-License-Identifier: GPL-3.0-only
// Puts the Krypt's collision shapes where the level has them. The same as tools/krypt_scene.py; see docs/krypt-map.md.
#pragma once
#include <string>
#include <vector>

#include "package.h"

namespace mka::krypt {

struct Body {
    std::string name;                // "sublevel..actor" as the running game has it; empty for walls and floors
    std::string thing;               // name of the kind of object, or of the shape
    bool moves = false;              // a door, a chest, a lift...: not part of the fixed walls
    std::vector<float> triangles;    // nine floats each, in centimetres
};

// Everything solid of the level. Give all its packages together: one can use shapes of another.
// `areas` are the two letters of the sublevels that are wanted, such as "CY".
std::vector<Body> read_scene(const std::vector<const Package*>& packages, const std::vector<std::string>& areas);

// A spot with a name or a danger, from the level's own map and objects.
struct Mark { std::string name; float x = 0, y = 0, z = 0; };
// Spots that uncover a part of the game's map; the name is the game's internal one.
std::vector<Mark> read_places(const Package& package);
// Swinging axes, pendulums, smashers: where the object is fixed.
std::vector<Mark> read_hazards(const Package& package);

}  // namespace mka::krypt
