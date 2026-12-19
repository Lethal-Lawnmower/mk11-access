// SPDX-License-Identifier: GPL-3.0-only
#include "kinds.h"

#include <iterator>

namespace mka::krypt {
namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) if (c >= 'A' && c <= 'Z') c += 32;
    return out;
}
bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

// The first line whose part is in the name counts. A null word: not for the list.
struct Line { const char* part; const wchar_t* word; Category category; Noise noise; };
using C = Category;
using N = Noise;
constexpr Line kLines[] = {
    {"chest_04_spear", nullptr, C::Chests, N::Chest}, {"bust", nullptr, C::Chests, N::Chest},
    {"chest_04", L"Spear chest", C::Chests, N::Chest}, {"chest_05", L"Hammer chest", C::Chests, N::Chest},
    {"chest_06", L"Blindfold chest", C::Chests, N::Chest}, {"kronika_chest", L"Kronika's chest", C::Chests, N::Chest}, {"chest", L"Chest", C::Chests, N::Chest},
    {"ermac_spire", L"Soul spire", C::Spires, N::Spire},
    {"elevator", nullptr, C::Lifts, N::Door}, {"hammer_altar", nullptr, C::KeyObjects, N::KeyObject}, {"krypt_head_", nullptr, C::KeyObjects, N::KeyObject},
    {"getshaokhanhammer", L"Shao Kahn's hammer", C::KeyObjects, N::KeyObject}, {"get_shaokhanhammer", L"Shao Kahn's hammer", C::KeyObjects, N::KeyObject},
    {"scorpionspear", L"Scorpion's spear", C::KeyObjects, N::KeyObject}, {"kenshiblindfold", L"Kenshi's blindfold", C::KeyObjects, N::KeyObject},
    {"pit_victim", L"Body with Ermac's amulet", C::KeyObjects, N::KeyObject}, {"horn", L"Cracked Horn of Motaro", C::KeyObjects, N::KeyObject},
    {"raiden_staff", L"Raiden's staff", C::KeyObjects, N::KeyObject}, {"pedestal_raiden", L"Broken Raiden statue", C::KeyObjects, N::KeyObject},
    {"headspike", L"Head spike", C::KeyObjects, N::KeyObject}, {"reptile_statue", L"Reptile statue", C::KeyObjects, N::KeyObject},
    {"eldergodpuzzle", L"Amulet wheel", C::KeyObjects, N::KeyObject}, {"flamejet_slot", L"Slot for a heart, soul or mind", C::KeyObjects, N::KeyObject},
    {"waterpuzzle", L"Water puzzle", C::KeyObjects, N::KeyObject}, {"hanginglight", L"Hanging light", C::KeyObjects, N::KeyObject}, {"hanginglamp", L"Hanging lamp", C::KeyObjects, N::KeyObject},
    {"chain_pull_broken", nullptr, C::KeyObjects, N::KeyObject}, {"chain_pull", L"Chain", C::KeyObjects, N::KeyObject}, {"lever", L"Lever", C::KeyObjects, N::KeyObject},
    {"gong_02", L"Second gong", C::KeyObjects, N::KeyObject}, {"gong", L"First gong", C::KeyObjects, N::KeyObject},
    {"skeletongate", L"Skeleton key gate", C::Doors, N::Door}, {"goro_door_left", nullptr, C::Doors, N::Door}, {"goro_door", L"Goro's door", C::Doors, N::Door},
    {"door_flamejet", L"Door with three slots", C::Doors, N::Door}, {"dragonlogodoor", L"Dragon logo door", C::Doors, N::Door}, {"pendulum_door", L"Pendulum door", C::Doors, N::Door},
    {"armourydoor", L"Armory door", C::Doors, N::Door}, {"door_wood", L"Wooden door", C::Doors, N::Door}, {"hammerdoor", L"Breakable door", C::Doors, N::WeakWall},
    {"hammerwall", L"Weak wall", C::Doors, N::WeakWall}, {"kenshiwallbreakable", L"Hidden wall", C::Doors, N::WeakWall}, {"gl_kenshiwall", L"Hidden wall", C::Doors, N::WeakWall},
    {"dojokenshiwall", L"Hidden wall", C::Doors, N::WeakWall}, {"kenshi", nullptr, C::Doors, N::Door},
    {"ermacrubble", L"Rubble, needs Ermac's amulet", C::Doors, N::Door}, {"rockslide", L"Rockslide, needs Ermac's amulet", C::Doors, N::Door},
    {"repairablewalkway", L"Broken bridge, needs Ermac's amulet", C::Doors, N::Door},
    {"bloatedbody", L"Bloated body", C::Bodies, N::Breakable}, {"hangingbody", L"Hanging body", C::Bodies, N::Breakable},
    {"monk", L"Monk", C::Bodies, N::Breakable}, {"skeleton", L"Skeleton", C::Bodies, N::Breakable},
    {"pot_0", L"Pot", C::Breakables, N::Breakable}, {"foodog", L"Stone lion", C::Breakables, N::Breakable}, {"eggsac", L"Egg sac", C::Breakables, N::Breakable},
    {"brazier", L"Brazier", C::Breakables, N::Breakable},
    {"kiosk", L"Kronika's kiosk, refills chests", C::Services, N::Service}, {"shrine", L"Shrine", C::Services, N::Service}, {"forge", L"Forge", C::Services, N::Service},
};

struct Word { const char* name; const wchar_t* word; };
constexpr Word kPlaces[] = {
    {"StartLocation", L"Start room"}, {"Hammer", L"Palace hall, hammer side"}, {"ShangThrone", L"Throne room"}, {"ShangTreasure01", L"Throne room, first treasury"},
    {"ShangTreasure02", L"Throne room, second treasury"}, {"DeadWoods", L"Dead Woods"}, {"MainCourtyard", L"Courtyard"}, {"Gong01", L"First gong"}, {"Garden", L"Gardens"}, {"Bank", L"Vault"},
    {"CYToForge", L"Doors to the forge"}, {"Forge", L"Forge"}, {"MountainPass", L"Mountain pass"}, {"Pit01", L"Pit, first bridge"}, {"Pit02", L"Pit, far side"}, {"Shrine", L"Shrine"},
    {"ElderGodTop", L"Elder God gate, above"}, {"ElderGodBottom", L"Elder God gate, below"}, {"CYCave", L"Courtyard cave"}, {"CYHive", L"Courtyard hive"}, {"LowerCourtyard", L"Lower courtyard"},
    {"LogoPuzzle", L"Dragon logo puzzle"}, {"WoodenBridge", L"Wooden bridge"}, {"WarriorShrine", L"Warrior Shrine"}, {"KenshiPuzzle", L"Four chains puzzle"}, {"Sacrifice", L"The Sacrifice"},
    {"Dojo", L"Dojo"}, {"GoroDoor", L"Goro's door"}, {"GLLift", L"Lift to Goro's Lair"}, {"CYBalcony", L"Balcony over the courtyard"}, {"CYBalconyRoom", L"Balcony room"},
    {"GoroTunnel", L"Tunnel into Goro's Lair"}, {"GoroLiftBottom", L"Goro's Lair, lift to the cave"}, {"Antechamber", L"Antechamber"}, {"FlameJetHall", L"Hall of flames"}, {"Kollector", L"The Kollector"},
    {"LiftToHammer", L"Goro's Lair, lift to the palace"}, {"GorosThrone", L"Goro's throne"}, {"TreasureRoom", L"Treasure room"}, {"KenshiJail", L"Jails"}, {"KenshiRoom", L"Kenshi's room"},
    {"KenshiTunnel", L"Kenshi's tunnel"}, {"Armory", L"Armory"}, {"DiningHall", L"Dining hall"}, {"AxeHall01", L"Hall of axes"}, {"TortureHalls", L"Torture halls"}, {"PendulumRoom", L"Goro's fortress"},
    {"PendulumTreasure", L"Goro's fortress, treasure"}, {"Hive01", L"Kytinn Hive"}, {"Hive03", L"Kytinn Hive, deep end"}, {"ReptileRoom", L"Reptile's room"}, {"TortureJail", L"Torture jail"},
    {"TortureChamber", L"Torture chamber"}, {"PitLift", L"Lift to the pit"}, {"PitBottom", L"Bottom of the pit"}, {"BalconyLift", L"Lift to the balcony"},
};

}  // namespace

const wchar_t* category_name(Category category) {
    static constexpr const wchar_t* kNames[] = {L"Chests", L"Soul spires", L"Levers, chains and key objects", L"Doors and walls", L"Bodies", L"Pots and other breakables", L"Forge, shrine and kiosk",
                                                L"Lifts", L"Places"};
    static_assert(std::size(kNames) == static_cast<size_t>(Category::kCount));
    return kNames[static_cast<size_t>(category)];
}

Kind kind_of(std::string_view asset) {
    const std::string name = lower(asset);
    if (name.rfind("tresury_", 0) == 0) {  // "Tresury_CrownOfJerrod": the name is in the asset
        std::wstring word;
        for (const char c : asset.substr(8)) {
            if (c >= 'A' && c <= 'Z' && !word.empty()) word += L' ';
            word += static_cast<wchar_t>(static_cast<unsigned char>(c));
        }
        return {true, Category::KeyObjects, word, Noise::KeyObject};
    }
    for (const Line& line : kLines)
        if (has(name, line.part)) return line.word ? Kind{true, line.category, line.word, line.noise} : Kind{};
    return {};
}

Role role_of(std::string_view thing) {
    const std::string name = lower(thing);
    for (const char* part : {"elevator", "cagedoor", "cageplatform", "cagetop", "pendulum_01", "smasher", "swingaxe", "level_collision_key"}) if (has(name, part)) return Role::Ignored;
    for (const char* part : {"chest", "spire", "monk", "pot_0", "skeleton0", "lever", "chain_pull", "headspike", "foodog", "gong", "pedestal", "brazier", "shrine", "dummy", "box_moving", "pedastal"})
        if (has(name, part)) return Role::Furniture;
    return Role::Door;
}

std::wstring obstacle_word(std::string_view thing) {
    const Kind kind = kind_of(thing);
    if (kind.known && kind.category == Category::Doors) return kind.word;
    const std::string name = lower(thing);
    if (has(name, "drawbridge")) return L"Drawbridge";
    if (has(name, "level_collision")) return L"Bridge";  // the invisible walls in front of the broken bridge and the drawbridge
    if (has(name, "goro_door") || has(name, "gorodoor")) return L"Goro's door";
    return has(name, "egg") ? L"Egg sac" : has(name, "gate") || has(name, "grate") || has(name, "bars") ? L"Gate" : has(name, "door") ? L"Door" : has(name, "wall") ? L"Wall" : L"Something";
}

const Opener* opener_of(std::string_view barrier) {
    static constexpr const char* kFirstGong = "Krypt_STI_Global_Event..MK11KryptStaticActor_11";
    static constexpr const char* kSecondGong = "Krypt_STI_Global_Event..MK11KryptStaticActor_12";
    static constexpr const wchar_t *kChain = L"opens with a chain", *kLever = L"opens with a lever";
    static constexpr Opener kOpeners[] = {
        {"Krypt_STI_Global_Event..InterpActor_6", kFirstGong, L"opens with the first gong", false}, {"Krypt_STI_Global_Event..InterpActor_7", kFirstGong, L"opens with the first gong", false},
        {"Krypt_STI_Global_Event..InterpActor_4", kSecondGong, L"opens with the second gong", false}, {"Krypt_STI_Global_Event..InterpActor_9", kSecondGong, L"opens with the second gong", false},
        {"Krypt_STI_Global_Event..InterpActor_12", "", L"opens with 10 heads on the spikes"}, {"Krypt_STI_Global_Event..InterpActor_13", "", L"opens with 10 heads on the spikes"},
        {"Krypt_STI_Global_Event..InterpActor_16", "", L"opens with 15 heads on the spikes"}, {"Krypt_STI_Global_Event..InterpActor_17", "", L"opens with 15 heads on the spikes"},
        {"Krypt_STI_Global_Event..InterpActor_14", "", L"opens with 25 heads on the spikes"}, {"Krypt_STI_Global_Event..InterpActor_15", "", L"opens with 25 heads on the spikes"},
        {"Krypt_STI_Global_Event..StaticMeshActor_6", "Krypt_STI_Global_Event..MK11KryptStaticActor_0", L"needs Ermac's amulet"},
        {"Krypt_STI_TR_Design..InterpActor_0", "Krypt_STI_TR_Design..MK11KryptStaticActor_17", L"opens with the two chests in the start room"},
        {"Krypt_STI_TR_Design..InterpActor_1", "Krypt_STI_TR_Design..MK11KryptStaticActor_17", L"opens with the two chests in the start room"},
        {"Krypt_STI_CY_Event..InterpActor_0", "Krypt_STI_CY_Event..MK11KryptStaticActor_7", kChain}, {"Krypt_STI_CY_Event..InterpActor_17", "Krypt_STI_CY_Event..MK11KryptStaticActor_12", kChain},
        {"Krypt_STI_CY_Event..InterpActor_1", "Krypt_STI_CY_Event..MK11KryptStaticActor_5", kLever}, {"Krypt_STI_CY_Event..InterpActor_2", "Krypt_STI_CY_Event..MK11KryptStaticActor_6", kLever},
        {"Krypt_STI_CY_Event..InterpActor_8", "Krypt_STI_CY_Event..MK11KryptStaticActor_14", kLever},
        {"Krypt_STI_CY_Event..InterpActor_7", "Krypt_STI_CY_Event..MK11KryptStaticActor_8", L"opens with the dragon logo puzzle", false},
        {"Krypt_STI_CY_Event..InterpActor_12", "Krypt_STI_CY_Event..MK11KryptStaticActor_283", L"comes down with the spear on two lamps", false},
        {"Krypt_STI_CY_Event..StaticMeshActor_2", "Krypt_STI_CY_Event..MK11KryptStaticActor_283", L"comes down with the spear on two lamps", false},
        {"Krypt_STI_CY_KenshiVision..InterpActor_0", "Krypt_STI_CY_KenshiVision..MK11KryptInterpActor_0", L"opens with three amulets", false},
        {"Krypt_STI_CY_KenshiVision..InterpActor_71", "Krypt_STI_CY_KenshiVision..MK11KryptStaticActor_1", L"opens with the body pillar puzzle", false},
        {"Krypt_STI_CY_KenshiVision..InterpActor_76", "Krypt_STI_CY_KenshiVision..MK11KryptStaticActor_1", L"opens with the body pillar puzzle", false},
        {"Krypt_STI_CY_Blockout..MK11KryptStaticActor_0", "", L"opens with four chains"},
        {"Krypt_STI_GC_Event..InterpActor_8", "Krypt_STI_GC_Event..MK11KryptStaticActor_2", kChain}, {"Krypt_STI_GL_Event..InterpActor_0", "Krypt_STI_GL_Event..MK11KryptStaticActor_0", kChain},
        {"Krypt_STI_GL_Event..InterpActor_12", "Krypt_STI_GL_Event..MK11KryptStaticActor_15", kChain}, {"Krypt_STI_GL_Event..InterpActor_2", "Krypt_STI_GL_Event..MK11KryptStaticActor_2", kChain},
        {"Krypt_STI_GL_Event..InterpActor_3", "Krypt_STI_GL_Event..MK11KryptStaticActor_5", kChain}, {"Krypt_STI_GL_Event..InterpActor_4", "Krypt_STI_GL_Event..MK11KryptStaticActor_7", kChain},
        {"Krypt_STI_GL_Event..InterpActor_8", "Krypt_STI_GL_Event..MK11KryptStaticActor_10", kChain}, {"Krypt_STI_GL_Event..InterpActor_9", "Krypt_STI_GL_Event..MK11KryptStaticActor_11", kChain},
        // All that stands in Goro's doorway.
        {"Krypt_STI_CY_Design..InterpActor_26", "", L"needs the Cracked Horn of Motaro"}, {"Krypt_STI_CY_Design..MK11KryptInterpActor_0", "", L"needs the Cracked Horn of Motaro"},
        {"Krypt_STI_CY_Design..MK11KryptStaticActor_240", "", L"needs the Cracked Horn of Motaro"},
    };
    for (const Opener& o : kOpeners) if (barrier == o.barrier) return &o;
    return nullptr;
}

std::wstring_view tool_source(std::string_view thing) {
    const std::string name = lower(thing);
    if (has(name, "hammerwall") || has(name, "hammerdoor")) return L"Shao Kahn's hammer";
    if (has(name, "kenshi")) return L"Kenshi's blindfold";
    if (has(name, "ermacrubble") || has(name, "rockslide") || has(name, "repairablewalkway")) return L"Body with Ermac's amulet";
    if (has(name, "goro_door") || has(name, "gorodoor")) return L"Cracked Horn of Motaro";
    if (has(name, "drawbridge")) return L"Scorpion's spear";
    return {};
}

bool is_hazard(std::string_view thing) {
    const std::string name = lower(thing);
    return has(name, "swingaxe") || has(name, "pendulum_01") || has(name, "smasher") || has(name, "dragon_flame");
}

std::wstring place_word(std::string_view place) {
    for (const Word& w : kPlaces) if (place == w.name) return w.word;
    return {};
}

}  // namespace mka::krypt
