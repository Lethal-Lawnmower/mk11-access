// SPDX-License-Identifier: GPL-3.0-only
// Where the Krypt player can stand, which places are connected, and the way from one to another.
// No Windows and no game in here. Units: centimetres, as the game's coordinates.
#pragma once
#include <array>
#include <cstdint>
#include <iosfwd>
#include <limits>
#include <string>
#include <vector>

#include "scene.h"

namespace mka::krypt {

struct Spot { float x = 0, y = 0, z = 0; };

// Something that can stand in the way and can be gone: a door, a gate, a chest, a pot.
struct Barrier {
    std::string name, thing;         // as in Body
    Spot centre, from, to;           // a ray between these two meets it, and no fixed wall
    uint8_t probe = 0;               // 1 if such a ray was found
    std::vector<int32_t> places;     // where nobody can stand while it is there
};

class WalkMap {
public:
    struct Place { int16_t x, y; float z; uint8_t room, spare[3] = {}; };  // room: cells to the nearest edge or wall, at most 4
    static constexpr float kCell = 15, kRadius = 28, kHeight = 170, kStep = 40;
    static constexpr int kNone = -1;

    // The game never has both halves loaded, so they are two layers that only lifts connect.
    enum Layer { Surface, Lair, kLayers };
    // The surface first.
    void add_layer(Layer layer, const std::vector<Body>& bodies);
    // Connects the layers: two spots, one at each end of a lift.
    void add_lift(Spot upper, Spot lower);
    int lifts() const { return static_cast<int>(lifts_.size()); }
    Spot lift_end(int lift, bool upper) const { return spot(upper ? lifts_[lift].from : lifts_[lift].to); }
    // Where a lift's platform is. It can only be entered there: there is no button to call it.
    enum class LiftAt : uint8_t { Unknown, Upper, Lower };

    // Drops what is not connected with a place, all barriers open: tops of rocks and walls.
    void keep_connected(int with);

    bool empty() const { return places_.empty(); }
    int size() const { return static_cast<int>(places_.size()); }
    Spot spot(int place) const { const Place& p = places_[place]; return {(p.x + 0.5f) * kCell, (p.y + 0.5f) * kCell, p.z}; }
    Layer layer(int place) const { return place < layers_[Surface].first + layers_[Surface].count ? Surface : Lair; }
    // The layer a position belongs to: everything of the lair lies below everything of the surface.
    static Layer layer_at(float z) { return z < -2650 ? Lair : Surface; }
    // Nearest place within the given distances, or kNone. With `among`, only places the field reaches.
    // Once the map is complete: looks up all neighbours, which makes every search several times faster.
    void prepare();
    struct Field;
    int nearest(Spot at, float flat, float up, const Field* among = nullptr) const;

    const std::vector<Barrier>& barriers() const { return barriers_; }
    // What each place costs now. Set from the state of the barriers.
    enum class Pass : uint8_t { Free, Costly, Unsure, Blocked, Shut };  // Unsure: a door nobody has looked at yet; Shut: no way through, whatever `through` is
    struct Field {
        static constexpr float kFar = std::numeric_limits<float>::infinity();
        std::vector<float> length;   // way from the start, in cm; kFar where there is none
        std::vector<int32_t> next;   // next place towards the start
        float at(int place) const { return place < 0 || place >= static_cast<int>(length.size()) ? kFar : length[place]; }
    };
    // Ways between all places and the nearest of `starts`. Blocked places cost `through` centimetres; kFar: no way through.
    // `towards`: the player walks to the start, otherwise away from it. It matters for `lifts`, the state of each; Unknown: both ways.
    Field field(const std::vector<int>& starts, const std::vector<Pass>& pass, float through, const std::vector<LiftAt>& lifts = {}, bool towards = false) const;
    // Goes on from a field after some Shut places became Blocked or better. What was reached before keeps its way.
    void extend(Field& field, const std::vector<int32_t>& opened, const std::vector<Pass>& pass, float through, const std::vector<LiftAt>& lifts) const;
    // Whether the field reaches this place or one next to it.
    bool beside(int place, const Field& field) const;
    // The way from a place to the start of the field: the places one after another.
    std::vector<int> way(const Field& field, int from) const;
    float distance(int a, int b) const;
    // Whether one can walk straight from one place to another.
    bool straight(int from, int to, const std::vector<Pass>& pass) const;

    bool save(std::ostream& out) const;
    bool load(std::istream& in);
private:
    // Places by their way, in steps of one cell. No step is shorter than that, so the order inside a step does not matter.
    struct Queue {
        std::vector<std::vector<std::pair<float, int>>> steps;
        void push(float length, int place) {
            const size_t at = static_cast<size_t>(length / kCell);
            if (at >= steps.size()) steps.resize(at + 256);
            steps[at].push_back({length, place});
        }
    };
    void spread(Field& field, Queue& open, const std::vector<uint8_t>& fixed, const std::vector<Pass>& pass, float through, const std::vector<LiftAt>& lifts, bool towards) const;
    struct LayerGrid { int first = 0, count = 0, x0 = 0, y0 = 0, width = 0, height = 0; std::vector<int32_t> column; };  // column: first place of each cell, one more at the end
    struct Link { int from, to; };
    void index(LayerGrid& g);
    template <typename Visit> void neighbours(int place, Visit visit) const;  // visit(place, length)
    int step_to(int place, int dx, int dy) const;
    std::vector<Place> places_;
    std::vector<std::array<int32_t, 8>> around_;  // the neighbours of each place, sides first; made by prepare()
    LayerGrid layers_[kLayers];
    std::vector<Barrier> barriers_;
    std::vector<Link> lifts_;
};

}  // namespace mka::krypt
