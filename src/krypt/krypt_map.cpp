// SPDX-License-Identifier: GPL-3.0-only
#include "krypt_map.h"

#include <cmath>
#include <istream>
#include <ostream>
#include <unordered_set>

namespace mka::krypt {
namespace {

constexpr Spot kStart = {10000, 160, 130};  // in the start room
constexpr uint32_t kFormat = 0x3450414D;    // "MAP4"; changes with the way the map is made

// The drawbridge is raised in the files, and events turn it down around its hinge. Its lowered shape is the floor there;
// the raised one and an invisible wall are barriers until it falls.
void add_lowered_drawbridge(std::vector<Body>& bodies) {
    constexpr Spot kHinge = {-3222.3f, -6453.6f, -908.9f};
    constexpr float kTurn = (56.2555f - 0.1044f) * 3.14159265f / 180;  // from the first to the last key of its track
    for (size_t i = 0; i < bodies.size(); ++i) {
        if (bodies[i].name != "Krypt_STI_CY_Event..InterpActor_12") continue;
        Body lowered;
        lowered.triangles = bodies[i].triangles;
        for (size_t k = 0; k + 2 < lowered.triangles.size(); k += 3) {
            float &x = lowered.triangles[k], &z = lowered.triangles[k + 2];
            const float dx = x - kHinge.x, dz = z - kHinge.z;
            x = kHinge.x + dx * std::cos(kTurn) + dz * std::sin(kTurn);
            z = kHinge.z - dx * std::sin(kTurn) + dz * std::cos(kTurn);
        }
        bodies.push_back(std::move(lowered));
        return;
    }
}

int64_t square(float x, float y) { return int64_t{static_cast<int>(std::floor(x / 500))} << 32 ^ static_cast<uint32_t>(static_cast<int>(std::floor(y / 500))); }

template <typename T> void put(std::ostream& out, const T& v) { out.write(reinterpret_cast<const char*>(&v), sizeof v); }
template <typename T> bool take(std::istream& in, T& v) { return static_cast<bool>(in.read(reinterpret_cast<char*>(&v), sizeof v)); }

void put_marks(std::ostream& out, const std::vector<Mark>& marks) {
    put(out, static_cast<uint32_t>(marks.size()));
    for (const Mark& m : marks) {
        put(out, static_cast<uint32_t>(m.name.size()));
        out.write(m.name.data(), m.name.size());
        put(out, m.x), put(out, m.y), put(out, m.z);
    }
}
bool take_marks(std::istream& in, std::vector<Mark>& marks) {
    uint32_t count = 0, letters = 0;
    if (!take(in, count) || count > 10000) return false;
    marks.resize(count);
    for (Mark& m : marks) {
        if (!take(in, letters) || letters > 1000) return false;
        m.name.resize(letters);
        if (!in.read(m.name.data(), letters) || !take(in, m.x) || !take(in, m.y) || !take(in, m.z)) return false;
    }
    return true;
}

}  // namespace

const std::vector<Lift>& KryptMap::lifts() {
    static const std::vector<Lift> kLifts = {
        {L"Lift in the palace, down to Goro's Lair", {4356, 222, 2}}, {L"Lift in Goro's Lair, up to the palace", {4356, 222, -4018}},
        {L"Lift behind Goro's door, down to Goro's Lair", {8676, -4963, -628}}, {L"Lift in Goro's Lair, up to the cave behind Goro's door", {8676, -4963, -4241}},
        {L"Lift on the balcony, down to the jail", {-6772, 2678, -478}}, {L"Lift in the jail, up to the balcony", {-6772, 2678, -3626}},
        {L"Lift at the bottom of the pit, down to Goro's Lair", {-5146, -2273, -2202}}, {L"Lift in Goro's Lair, up to the bottom of the pit", {-5146, -2273, -3387}},
    };
    return kLifts;
}

bool KryptMap::build(const Package& island, const Package& lair) {
    *this = {};
    if (!island.good() || !lair.good()) return false;
    const std::vector<const Package*> both = {&island, &lair};
    std::vector<Body> scenes[2] = {read_scene(both, {"CY", "CS", "GT", "PT", "PB", "TR", "Gl"}), read_scene(both, {"GL", "GC", "GT", "Gl"})};
    add_lowered_drawbridge(scenes[0]);
    walk.add_layer(WalkMap::Surface, scenes[0]);
    walk.add_layer(WalkMap::Lair, scenes[1]);
    for (size_t i = 0; i + 1 < lifts().size(); i += 2) walk.add_lift(lifts()[i].at, lifts()[i + 1].at);
    const int start = walk.nearest(kStart, 300, 200);
    if (start == WalkMap::kNone) return false;
    // Walls far from every place one can reach, such as mountains, do nothing for the sound.
    walk.keep_connected(start);
    std::unordered_set<int64_t> near_places[2];
    for (int i = 0; i < walk.size(); ++i) {
        const Spot s = walk.spot(i);
        for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) near_places[walk.layer(i)].insert(square(s.x + dx * 500, s.y + dy * 500));
    }
    for (int layer = 0; layer < 2; ++layer)
        for (const Body& b : scenes[layer]) {
            if (b.moves) continue;
            for (size_t i = 0; i + 8 < b.triangles.size(); i += 9) {
                const float* t = &b.triangles[i];
                const float x = (t[0] + t[3] + t[6]) / 3, y = (t[1] + t[4] + t[7]) / 3, z = (t[2] + t[5] + t[8]) / 3;
                // The tunnel between the halves is in both scenes.
                if (WalkMap::layer_at(z) == layer && near_places[layer].count(square(x, y))) walls.insert(walls.end(), t, t + 9);
            }
        }
    places = read_places(island);
    hazards = read_hazards(island);
    return true;
}

bool KryptMap::save(std::ostream& out) const {
    put(out, kFormat);
    put_marks(out, places);
    put_marks(out, hazards);
    put(out, static_cast<uint32_t>(walls.size()));
    out.write(reinterpret_cast<const char*>(walls.data()), walls.size() * sizeof(float));
    return walk.save(out);
}

bool KryptMap::made_like_this(std::istream& in) {
    uint32_t format = 0;
    return take(in, format) && format == kFormat;
}

bool KryptMap::load(std::istream& in) {
    *this = {};
    uint32_t format = 0, count = 0;
    if (take(in, format) && format == kFormat && take_marks(in, places) && take_marks(in, hazards) && take(in, count) && count < 100'000'000) {
        walls.resize(count);
        if (in.read(reinterpret_cast<char*>(walls.data()), count * sizeof(float)) && walk.load(in)) return true;
    }
    *this = {};
    return false;
}

}  // namespace mka::krypt
