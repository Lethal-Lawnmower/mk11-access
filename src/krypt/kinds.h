// SPDX-License-Identifier: GPL-3.0-only
// The mod's own words for the Krypt's objects and places. The game has names for them only inside its files.
#pragma once
#include <string>
#include <string_view>

namespace mka::krypt {

enum class Category { Chests, Spires, KeyObjects, Doors, Bodies, Breakables, Services, Lifts, Places, kCount };
const wchar_t* category_name(Category category);

enum class Noise { Beacon, Arrived, Chest, Spire, KeyObject, Door, WeakWall, Breakable, Service, Hazard, kCount };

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
// What opens a barrier that is no object to use itself, from the level's event graphs. Names are the game's fixed ones.
struct Opener {
    const char* barrier;
    const char* object = "";   // has to be used; empty: nothing that can be pointed at
    const wchar_t* how = L"";
    bool once = true;          // the object is used up, so while it can be used the barrier is closed
};
const Opener* opener_of(std::string_view barrier);
// The object that gives the tool this barrier needs, by the mod's own word for it; empty if none.
std::wstring_view tool_source(std::string_view thing);
bool is_hazard(std::string_view thing);

// Words for a place of the level's own map. Empty: not worth a line in the list.
std::wstring place_word(std::string_view place);

}  // namespace mka::krypt
