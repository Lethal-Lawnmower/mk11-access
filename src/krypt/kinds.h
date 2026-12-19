// SPDX-License-Identifier: GPL-3.0-only
// The mod's own words for the Krypt's objects and places. The game has names for them only inside its files.
#pragma once
#include <string>
#include <string_view>

namespace mka::krypt {

enum class Category { Chests, Spires, KeyObjects, Doors, Bodies, Breakables, Services, Lifts, Places, kCount };
const wchar_t* category_name(Category category);

enum class Noise { Beacon, BeaconSide, BeaconBehind, Arrived, Chest, Spire, KeyObject, Door, Breakable, Service, Hazard, kCount };

struct Kind {
    bool known = false;    // false: nothing the list should hold
    Category category = Category::KeyObjects;
    std::wstring word;
    Noise noise = Noise::KeyObject;
};
// `asset` is the name of the kind of object in the game, such as "Krypt_Chest_01".
Kind kind_of(std::string_view asset);

// What a solid movable thing means for the way.
enum class Role {
    Door,       // in the way while it is there
    Furniture,  // stays where it is: walk around it
    Ignored,    // a lift, or part of one
};
Role role_of(std::string_view thing);
std::wstring obstacle_word(std::string_view thing);
bool is_hazard(std::string_view thing);

// Words for a place of the level's own map. Empty: not worth a line in the list.
std::wstring place_word(std::string_view place);

}  // namespace mka::krypt
