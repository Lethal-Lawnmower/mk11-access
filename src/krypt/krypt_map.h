// SPDX-License-Identifier: GPL-3.0-only
// Everything the mod makes of the Krypt's files: where one can walk, the walls for the sound, places and dangers.
// Made on the player's own computer from the installed game, once, and kept in a file there.
#pragma once
#include <iosfwd>
#include <string>
#include <vector>

#include "walk_map.h"

namespace mka::krypt {

struct Lift { std::wstring word; Spot at; };

struct KryptMap {
    WalkMap walk;
    std::vector<float> walls;       // nine floats for each fixed triangle near a place one can reach
    std::vector<Mark> places, hazards;

    bool build(const Package& island, const Package& lair);
    bool save(std::ostream& out) const;
    bool load(std::istream& in);
    static bool made_like_this(std::istream& in);  // whether a saved map starts as this version of the mod writes it
    static const std::vector<Lift>& lifts();  // both ends of each, upper first
};

}  // namespace mka::krypt
