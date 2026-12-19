// SPDX-License-Identifier: GPL-3.0-only
#include "walk_map.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <istream>
#include <ostream>
#include <thread>
#include <unordered_map>

namespace mka::krypt {
namespace {

constexpr float kCell = WalkMap::kCell;
constexpr float kFlat = 0.6428f;      // cosine of 50 degrees, the steepest floor; assumed
constexpr int kReach = 2;             // cells the body covers to each side of its own
constexpr int kSmallest = 40;         // connected places below this are roofs, rocks and the like
constexpr float kLiftCost = 2500;

struct Span { float low, high; bool flat; };
struct Cells { int x0 = 0, y0 = 0, width = 0, height = 0; std::vector<std::vector<Span>> at; std::vector<Span>& operator()(int x, int y) { return at[size_t(y - y0) * width + x - x0]; } };

// Cuts a polygon to the side of a line on axis k where sign * (p[k] - at) >= 0.
void cut(const std::vector<float>& in, std::vector<float>& out, int k, float at, float sign) {
    out.clear();
    const size_t n = in.size() / 3;
    for (size_t i = 0; i < n; ++i) {
        const float *a = &in[i * 3], *b = &in[(i + 1) % n * 3];
        const float da = sign * (a[k] - at), db = sign * (b[k] - at);
        if (da >= 0) out.insert(out.end(), a, a + 3);
        if ((da >= 0) != (db >= 0)) for (int j = 0; j < 3; ++j) out.push_back(a[j] + da / (da - db) * (b[j] - a[j]));
    }
}

// Calls put(x, y, span) for every cell a triangle touches, only for rows from `first` to before `last`.
template <typename Put> void raster(const float* t, int first, int last, Put put) {
    const float u[3] = {t[3] - t[0], t[4] - t[1], t[5] - t[2]}, v[3] = {t[6] - t[0], t[7] - t[1], t[8] - t[2]};
    const float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (length < 1e-6f) return;
    const bool flat = std::fabs(n[2]) / length >= kFlat;
    const int top = std::max<int>(first, std::floor(std::min({t[1], t[4], t[7]}) / kCell)), bottom = std::min<int>(last - 1, std::floor(std::max({t[1], t[4], t[7]}) / kCell));
    thread_local std::vector<float> whole, a, row, c;
    whole.assign(t, t + 9);
    for (int y = top; y <= bottom; ++y) {
        cut(whole, a, 1, y * kCell, 1);
        cut(a, row, 1, (y + 1) * kCell, -1);
        if (row.empty()) continue;
        float left = 1e9f, right = -1e9f;
        for (size_t i = 0; i < row.size(); i += 3) left = std::min(left, row[i]), right = std::max(right, row[i]);
        for (int x = std::floor(left / kCell); x <= static_cast<int>(std::floor(right / kCell)); ++x) {
            cut(row, a, 0, x * kCell, 1);
            cut(a, c, 0, (x + 1) * kCell, -1);
            if (c.empty()) continue;
            Span s{1e9f, -1e9f, flat};
            for (size_t i = 2; i < c.size(); i += 3) s.low = std::min(s.low, c[i]), s.high = std::max(s.high, c[i]);
            put(x, y, s);
        }
    }
}

// Whether the body over the middle cell touches a cell that is dx, dy away.
bool touches(int dx, int dy) {
    const float x = std::max(0, std::abs(dx) * 2 - 1) * kCell / 2, y = std::max(0, std::abs(dy) * 2 - 1) * kCell / 2;
    return x * x + y * y < WalkMap::kRadius * WalkMap::kRadius;
}
bool in_the_way(const Span& s, float floor) { return s.high > floor + WalkMap::kStep && s.low < floor + WalkMap::kHeight; }

template <typename Work> void in_rows(int from, int to, Work work) {
    const int hands = std::clamp<int>(std::thread::hardware_concurrency() / 2, 1, 8), rows = 32;
    std::atomic<int> next = from;
    std::vector<std::thread> threads;
    for (int i = 0; i < hands; ++i)
        threads.emplace_back([&] { for (int y; (y = next.fetch_add(rows)) < to;) work(y, std::min(y + rows, to)); });
    for (std::thread& t : threads) t.join();
}

// The fixed triangles in squares of two metres, to ask what a short line meets.
class WallIndex {
public:
    explicit WallIndex(const std::vector<Body>& bodies) {
        for (const Body& b : bodies) {
            if (b.moves) continue;
            for (size_t i = 0; i + 8 < b.triangles.size(); i += 9) {
                const float* t = &b.triangles[i];
                const auto [x0, x1] = std::minmax({t[0], t[3], t[6]});
                const auto [y0, y1] = std::minmax({t[1], t[4], t[7]});
                for (int y = square(y0); y <= square(y1); ++y) for (int x = square(x0); x <= square(x1); ++x) at_[key(x, y)].push_back(t);
            }
        }
    }
    bool meets(const Spot& a, const Spot& b) const {
        for (int y = square(std::min(a.y, b.y)); y <= square(std::max(a.y, b.y)); ++y)
            for (int x = square(std::min(a.x, b.x)); x <= square(std::max(a.x, b.x)); ++x) {
                const auto found = at_.find(key(x, y));
                if (found != at_.end()) for (const float* t : found->second) if (crosses(t, a, b)) return true;
            }
        return false;
    }
    static bool crosses(const float* t, const Spot& a, const Spot& b) {
        const float d[3] = {b.x - a.x, b.y - a.y, b.z - a.z}, e[3] = {t[3] - t[0], t[4] - t[1], t[5] - t[2]}, f[3] = {t[6] - t[0], t[7] - t[1], t[8] - t[2]};
        const float p[3] = {d[1] * f[2] - d[2] * f[1], d[2] * f[0] - d[0] * f[2], d[0] * f[1] - d[1] * f[0]}, det = e[0] * p[0] + e[1] * p[1] + e[2] * p[2];
        if (std::fabs(det) < 1e-6f) return false;
        const float s[3] = {a.x - t[0], a.y - t[1], a.z - t[2]}, u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / det;
        const float q[3] = {s[1] * e[2] - s[2] * e[1], s[2] * e[0] - s[0] * e[2], s[0] * e[1] - s[1] * e[0]}, v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
        const float w = (f[0] * q[0] + f[1] * q[1] + f[2] * q[2]) / det;
        return u >= 0 && v >= 0 && u + v <= 1 && w >= 0 && w <= 1;
    }
private:
    static int square(float v) { return static_cast<int>(std::floor(v / 200)); }
    static int64_t key(int x, int y) { return int64_t{x} << 32 ^ static_cast<uint32_t>(y); }
    std::unordered_map<int64_t, std::vector<const float*>> at_;
};

// A short line through one of its large upright faces at the height of the body, with no fixed wall in it.
void find_probe(const Body& body, const WallIndex& walls, const std::vector<WalkMap::Place>& places, Barrier& barrier) {
    float low = 1e9f, high = -1e9f;
    for (int32_t p : barrier.places) low = std::min(low, places[p].z), high = std::max(high, places[p].z);
    struct Face { float size; Spot from, to; };
    std::vector<Face> faces;
    for (size_t i = 0; i + 8 < body.triangles.size(); i += 9) {
        const float* t = &body.triangles[i];
        const float u[3] = {t[3] - t[0], t[4] - t[1], t[5] - t[2]}, v[3] = {t[6] - t[0], t[7] - t[1], t[8] - t[2]};
        const float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]}, size = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (size < 1 || std::fabs(n[2]) > size * 0.5f) continue;
        constexpr float kHalf = 20;
        for (const auto& [a, b] : {std::pair{0.334f, 0.333f}, {0.6f, 0.2f}, {0.2f, 0.6f}, {0.2f, 0.2f}}) {
            const Spot c = {t[0] + a * u[0] + b * v[0], t[1] + a * u[1] + b * v[1], t[2] + a * u[2] + b * v[2]}, d = {n[0] / size * kHalf, n[1] / size * kHalf, n[2] / size * kHalf};
            if (c.z > low + 15 && c.z < high + 165) faces.push_back({size, {c.x + d.x, c.y + d.y, c.z + d.z}, {c.x - d.x, c.y - d.y, c.z - d.z}});
        }
    }
    std::stable_sort(faces.begin(), faces.end(), [](const Face& a, const Face& b) { return a.size > b.size; });
    for (size_t i = 0; i < faces.size() && i < 200; ++i)
        if (!walls.meets(faces[i].from, faces[i].to)) { barrier.from = faces[i].from, barrier.to = faces[i].to, barrier.probe = 1; return; }
}

}  // namespace

void WalkMap::add_layer(Layer which, const std::vector<Body>& bodies) {
    around_.clear();
    Cells cells;
    float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
    for (const Body& b : bodies)
        for (size_t i = 0; i + 1 < b.triangles.size(); i += 3)
            for (int k = 0; k < 2; ++k) low[k] = std::min(low[k], b.triangles[i + k]), high[k] = std::max(high[k], b.triangles[i + k]);
    if (low[0] > high[0]) return;
    cells.x0 = std::floor(low[0] / kCell) - 4;
    cells.y0 = std::floor(low[1] / kCell) - 4;
    cells.width = std::ceil(high[0] / kCell) + 5 - cells.x0;
    cells.height = std::ceil(high[1] / kCell) + 5 - cells.y0;
    if (cells.width > 8000 || cells.height > 8000) return;
    cells.at.resize(size_t(cells.width) * cells.height);
    const int bottom = cells.y0 + cells.height;
    in_rows(cells.y0, bottom, [&](int from, int to) {
        for (const Body& b : bodies)
            if (!b.moves) for (size_t i = 0; i + 8 < b.triangles.size(); i += 9) raster(&b.triangles[i], from, to, [&](int x, int y, const Span& s) { cells(x, y).push_back(s); });
    });
    // Where the body fits. Row by row; each row has its own list, so the order does not depend on the threads.
    std::vector<std::vector<Place>> rows(cells.height);
    constexpr int kEdge = 3;  // looks this far around; the outer four cells are empty
    in_rows(cells.y0 + kEdge, bottom - kEdge, [&](int from, int to) {
        for (int y = from; y < to; ++y)
            for (int x = cells.x0 + kEdge; x < cells.x0 + cells.width - kEdge; ++x) {
                std::vector<Span> floors;
                for (const Span& s : cells(x, y)) if (s.flat) floors.push_back(s);
                // A seam between two pieces of floor that is narrower than the body, up to three cells: the floor goes on over it.
                static_assert(3 * kCell < 2 * kRadius);
                for (const auto& [dx, dy] : {std::pair{1, 0}, {0, 1}})
                    for (const auto& [before, after] : {std::pair{1, 1}, {1, 2}, {2, 1}, {2, 2}, {1, 3}, {3, 1}})
                        for (const Span& one : cells(x - before * dx, y - before * dy)) {
                            if (!one.flat) continue;
                            for (const Span& other : cells(x + after * dx, y + after * dy)) {
                                if (!other.flat || std::fabs(one.high - other.high) > kStep / 2) continue;
                                const float high = (one.high + other.high) / 2;
                                if (std::none_of(floors.begin(), floors.end(), [&](const Span& s) { return std::fabs(s.high - high) <= kStep; })) floors.push_back({high, high, true});
                            }
                        }
                std::sort(floors.begin(), floors.end(), [](const Span& a, const Span& b) { return a.high < b.high; });
                std::vector<Place>& row = rows[y - cells.y0];
                const size_t before = row.size();
                for (const Span& s : floors) {
                    bool free = true;
                    for (int dy = -kReach; dy <= kReach && free; ++dy)
                        for (int dx = -kReach; dx <= kReach && free; ++dx)
                            if (touches(dx, dy)) for (const Span& o : cells(x + dx, y + dy)) if (in_the_way(o, s.high)) { free = false; break; }
                    if (!free) continue;
                    if (row.size() > before && s.high - row.back().z < kStep) row.back().z = s.high;  // the same floor, a higher layer
                    else row.push_back({static_cast<int16_t>(x), static_cast<int16_t>(y), s.high, 0});
                }
            }
    });
    LayerGrid& g = layers_[which];
    g = {size(), 0, cells.x0, cells.y0, cells.width, cells.height, {}};
    for (const auto& row : rows) places_.insert(places_.end(), row.begin(), row.end());
    g.count = size() - g.first;
    index(g);
    // Small islands go.
    std::vector<uint8_t> seen(g.count);
    std::vector<int> stack, island;
    std::vector<Place> kept;
    std::vector<uint8_t> keep(g.count);
    for (int i = g.first; i < size(); ++i) {
        if (seen[i - g.first]) continue;
        island.assign(1, i);
        seen[i - g.first] = 1;
        for (size_t at = 0; at < island.size(); ++at)
            neighbours(island[at], [&](int n, float) { if (!seen[n - g.first]) seen[n - g.first] = 1, island.push_back(n); });
        if (island.size() >= static_cast<size_t>(kSmallest)) for (int n : island) keep[n - g.first] = 1;
    }
    for (int i = 0; i < g.count; ++i) if (keep[i]) kept.push_back(places_[g.first + i]);
    places_.resize(g.first);
    places_.insert(places_.end(), kept.begin(), kept.end());
    g.count = static_cast<int>(kept.size());
    index(g);
    // Distance to the nearest edge, so that ways keep off walls and drops.
    std::vector<int> ring, after;
    for (int i = g.first; i < size(); ++i) {
        int sides = 0;
        for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) sides += step_to(i, dx, dy) != kNone;
        places_[i].room = sides == 4 ? 4 : 0;
        if (sides < 4) ring.push_back(i);
    }
    for (uint8_t room = 1; room < 4; ++room, ring.swap(after)) {
        after.clear();
        for (int i : ring) neighbours(i, [&](int n, float) { if (places_[n].room > room) places_[n].room = room, after.push_back(n); });
    }
    // What the movable things cover.
    const WallIndex walls(bodies);
    for (const Body& b : bodies) {
        if (!b.moves) continue;
        Barrier barrier;
        barrier.name = b.name;
        barrier.thing = b.thing;
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        std::vector<int32_t>& covered = barrier.places;
        for (size_t i = 0; i + 8 < b.triangles.size(); i += 9) {
            for (int k = 0; k < 9; ++k) lo[k % 3] = std::min(lo[k % 3], b.triangles[i + k]), hi[k % 3] = std::max(hi[k % 3], b.triangles[i + k]);
            raster(&b.triangles[i], cells.y0 + kReach, bottom - kReach, [&](int x, int y, const Span& s) {
                for (int dy = -kReach; dy <= kReach; ++dy)
                    for (int dx = -kReach; dx <= kReach; ++dx) {
                        const int cx = x + dx - g.x0, cy = y + dy - g.y0;
                        if (!touches(dx, dy) || cx < 0 || cy < 0 || cx >= g.width || cy >= g.height) continue;
                        const size_t c = size_t(cy) * g.width + cx;
                        for (int n = g.column[c]; n < g.column[c + 1]; ++n) if (in_the_way(s, places_[n].z)) covered.push_back(n);
                    }
            });
        }
        std::sort(covered.begin(), covered.end());
        covered.erase(std::unique(covered.begin(), covered.end()), covered.end());
        if (covered.empty()) continue;
        barrier.centre = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
        find_probe(b, walls, places_, barrier);
        barriers_.push_back(std::move(barrier));
    }
}

void WalkMap::index(LayerGrid& g) {
    g.column.assign(size_t(g.width) * g.height + 1, 0);
    for (int i = g.first; i < g.first + g.count; ++i) ++g.column[size_t(places_[i].y - g.y0) * g.width + places_[i].x - g.x0 + 1];
    g.column[0] = g.first;
    for (size_t c = 1; c < g.column.size(); ++c) g.column[c] += g.column[c - 1];
}

int WalkMap::step_to(int place, int dx, int dy) const {
    const Place& p = places_[place];
    const LayerGrid& g = layers_[layer(place)];
    const int x = p.x + dx - g.x0, y = p.y + dy - g.y0;
    if (x < 0 || y < 0 || x >= g.width || y >= g.height) return kNone;
    const size_t c = size_t(y) * g.width + x;
    int best = kNone;
    for (int n = g.column[c]; n < g.column[c + 1]; ++n)
        if (std::fabs(places_[n].z - p.z) <= kStep && (best == kNone || std::fabs(places_[n].z - p.z) < std::fabs(places_[best].z - p.z))) best = n;
    return best;
}

template <typename Visit> void WalkMap::neighbours(int place, Visit visit) const {
    if (!around_.empty()) {
        for (int i = 0; i < 8; ++i) if (const int n = around_[place][i]; n != kNone) visit(n, i < 4 ? kCell : kCell * 1.41421356f);
        return;
    }
    static constexpr int kSides[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    int side[4];
    for (int i = 0; i < 4; ++i) if ((side[i] = step_to(place, kSides[i][0], kSides[i][1])) != kNone) visit(side[i], kCell);
    // Across a corner only if both sides are free too.
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4;
        if (side[i] == kNone || side[j] == kNone) continue;
        const int n = step_to(side[i], kSides[j][0], kSides[j][1]);
        if (n != kNone && n == step_to(side[j], kSides[i][0], kSides[i][1])) visit(n, kCell * 1.41421356f);
    }
}

void WalkMap::prepare() {
    around_.clear();
    std::vector<std::array<int32_t, 8>> around(places_.size());
    for (int i = 0; i < size(); ++i) {
        around[i].fill(kNone);
        int side = 0, corner = 4;
        neighbours(i, [&](int n, float length) { around[i][length > kCell ? corner++ : side++] = n; });
    }
    around_ = std::move(around);
}

int WalkMap::nearest(Spot at, float flat, float up, const Field* among) const {
    const LayerGrid& g = layers_[layer_at(at.z)];
    if (!g.count) return kNone;
    const int x = std::floor(at.x / kCell) - g.x0, y = std::floor(at.y / kCell) - g.y0, reach = std::ceil(flat / kCell);
    int best = kNone;
    float shortest = 1e9f;
    const auto look = [&](int cx, int cy) {
        if (cx < 0 || cy < 0 || cx >= g.width || cy >= g.height) return;
        const size_t c = size_t(cy) * g.width + cx;
        for (int n = g.column[c]; n < g.column[c + 1]; ++n) {
            if (among && among->at(n) == Field::kFar) continue;
            const Spot s = spot(n);
            const float far = std::hypot(s.x - at.x, s.y - at.y), high = std::fabs(s.z - at.z);
            if (far <= flat && high <= up && far + high < shortest) shortest = far + high, best = n;
        }
    };
    // In squares around the spot, until no farther one can be nearer.
    for (int ring = 0; ring <= reach && (ring - 1) * kCell < shortest; ++ring) {
        for (int i = -ring; i <= ring; ++i) {
            look(x + i, y - ring);
            if (ring) look(x + i, y + ring);
        }
        for (int i = -ring + 1; i < ring; ++i) look(x - ring, y + i), look(x + ring, y + i);
    }
    return best;
}

void WalkMap::add_lift(Spot upper, Spot lower) {
    // Level with the platform: the floor of the shaft beside it can be a step too deep.
    const int a = nearest(upper, 700, 40), b = nearest(lower, 700, 40);
    if (a != kNone && b != kNone) lifts_.push_back({a, b});
}

void WalkMap::keep_connected(int with) {
    around_.clear();
    const Field all = field({with}, {}, 0);
    std::vector<int32_t> now(places_.size(), kNone);
    std::vector<Place> kept;
    int in_layer[kLayers] = {};
    for (int i = 0; i < size(); ++i) {
        if (all.at(i) == Field::kFar) continue;
        ++in_layer[layer(i)];
        now[i] = static_cast<int32_t>(kept.size());
        kept.push_back(places_[i]);
    }
    places_ = std::move(kept);
    layers_[Surface].first = 0;
    for (int l = 0; l < kLayers; ++l) layers_[l].count = in_layer[l];
    layers_[Lair].first = in_layer[Surface];
    for (LayerGrid& g : layers_) index(g);
    std::erase_if(barriers_, [&](Barrier& b) {
        for (int32_t& p : b.places) p = now[p];
        std::erase(b.places, kNone);
        return b.places.empty();
    });
    std::erase_if(lifts_, [&](Link& l) { l = {now[l.from], now[l.to]}; return l.from == kNone || l.to == kNone; });
}

WalkMap::Field WalkMap::field(const std::vector<int>& starts, const std::vector<Pass>& pass, float through, const std::vector<LiftAt>& lifts, bool towards) const {
    Field out;
    out.length.assign(places_.size(), Field::kFar);
    out.next.assign(places_.size(), kNone);
    Queue open;
    for (int s : starts) if (s >= 0 && s < size()) out.length[s] = 0, open.push(0, s);
    spread(out, open, {}, pass, through, lifts, towards);
    return out;
}

void WalkMap::extend(Field& field, const std::vector<int32_t>& opened, const std::vector<Pass>& pass, float through, const std::vector<LiftAt>& lifts) const {
    std::vector<uint8_t> fixed(places_.size());
    for (size_t i = 0; i < fixed.size(); ++i) fixed[i] = field.length[i] != Field::kFar;
    // From the reached places around them it goes on into the opened ones.
    Queue open;
    for (const int32_t p : opened) neighbours(p, [&](int n, float) { if (fixed[n]) open.push(field.length[n], n); });
    spread(field, open, fixed, pass, through, lifts, false);
}

void WalkMap::spread(Field& out, Queue& open, const std::vector<uint8_t>& fixed, const std::vector<Pass>& pass, float through, const std::vector<LiftAt>& lifts, bool towards) const {
    const auto offer = [&](int from, int n, float length) {
        if (length < out.length[n] && (fixed.empty() || !fixed[n])) out.length[n] = length, out.next[n] = from, open.push(length, n);
    };
    static constexpr float kNearWall[5] = {1.0f, 0.6f, 0.3f, 0.1f, 0};  // longer by this part, close to a wall
    for (size_t step = 0; step < open.steps.size(); ++step) for (size_t i = 0; i < open.steps[step].size(); ++i) {
        const auto [length, place] = open.steps[step][i];
        if (length > out.length[place]) continue;
        neighbours(place, [&](int n, float step) {
            if (length + step >= out.length[n]) return;  // most are done already
            const Pass p = n < static_cast<int>(pass.size()) ? pass[n] : Pass::Free;
            if (p == Pass::Shut || (p == Pass::Blocked && through == Field::kFar)) return;
            offer(place, n, length + step * (1 + kNearWall[places_[n].room]) + (p == Pass::Blocked ? through : p == Pass::Unsure ? 100 : p == Pass::Costly ? 60 : 0));
        });
        for (size_t k = 0; k < lifts_.size(); ++k) {
            const Link& l = lifts_[k];
            const LiftAt at = k < lifts.size() ? lifts[k] : LiftAt::Unknown;
            const bool down = at != LiftAt::Lower, up = at != LiftAt::Upper;  // rides that can be had now
            if (l.from == place && (towards ? up : down)) offer(place, l.to, length + kLiftCost);
            if (l.to == place && (towards ? down : up)) offer(place, l.from, length + kLiftCost);
        }
    }
}

bool WalkMap::beside(int place, const Field& field) const {
    bool found = field.at(place) != Field::kFar;
    neighbours(place, [&](int n, float) { found = found || field.at(n) != Field::kFar; });
    return found;
}

float WalkMap::distance(int a, int b) const {
    const Spot p = spot(a), q = spot(b);
    return std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z));
}

std::vector<int> WalkMap::way(const Field& field, int from) const {
    std::vector<int> out;
    if (field.at(from) == Field::kFar) return out;
    for (int at = from; at != kNone && out.size() < places_.size(); at = field.next[at]) out.push_back(at);
    return out;
}

bool WalkMap::straight(int from, int to, const std::vector<Pass>& pass) const {
    if (layer(from) != layer(to)) return false;
    const int dx = places_[to].x - places_[from].x, dy = places_[to].y - places_[from].y, steps = std::abs(dx) + std::abs(dy);
    int at = from, x = 0, y = 0;
    for (int i = 0; i < steps; ++i) {
        // One side at a time along the line, so that every cell it touches is tested.
        const bool sideways = std::abs(dx) * (2 * std::abs(y) + 1) >= std::abs(dy) * (2 * std::abs(x) + 1);
        const int sx = sideways ? (dx > 0) - (dx < 0) : 0, sy = sideways ? 0 : (dy > 0) - (dy < 0);
        at = step_to(at, sx, sy);
        if (at == kNone || (at < static_cast<int>(pass.size()) && pass[at] != Pass::Free)) return false;
        x += sx, y += sy;
    }
    return std::fabs(places_[at].z - places_[to].z) < kStep;
}

// ---- keeping it ------------------------------------------------------------

namespace {
template <typename T> void put(std::ostream& out, const T& v) { out.write(reinterpret_cast<const char*>(&v), sizeof v); }
template <typename T> bool take(std::istream& in, T& v) { return static_cast<bool>(in.read(reinterpret_cast<char*>(&v), sizeof v)); }
template <typename T> void put_all(std::ostream& out, const std::vector<T>& v) { put(out, static_cast<uint32_t>(v.size())); out.write(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(T)); }
template <typename T> bool take_all(std::istream& in, std::vector<T>& v) {
    uint32_t n = 0;
    if (!take(in, n) || n > 50'000'000) return false;
    v.resize(n);
    return static_cast<bool>(in.read(reinterpret_cast<char*>(v.data()), n * sizeof(T)));
}
void put_text(std::ostream& out, const std::string& s) { put_all(out, std::vector<char>(s.begin(), s.end())); }
bool take_text(std::istream& in, std::string& s) { std::vector<char> v; if (!take_all(in, v)) return false; s.assign(v.begin(), v.end()); return true; }
constexpr uint32_t kFormat = 0x314D574B;  // "KWM1"
}  // namespace

bool WalkMap::save(std::ostream& out) const {
    put(out, kFormat);
    put_all(out, places_);
    for (const LayerGrid& g : layers_) for (int v : {g.first, g.count, g.x0, g.y0, g.width, g.height}) put(out, v);
    put(out, static_cast<uint32_t>(barriers_.size()));
    for (const Barrier& b : barriers_) put_text(out, b.name), put_text(out, b.thing), put(out, b.centre), put(out, b.from), put(out, b.to), put(out, b.probe), put_all(out, b.places);
    put_all(out, lifts_);
    return static_cast<bool>(out);
}

bool WalkMap::load(std::istream& in) {
    *this = {};
    const auto read = [&] {
        uint32_t format = 0, count = 0;
        if (!take(in, format) || format != kFormat || !take_all(in, places_)) return false;
        for (LayerGrid& g : layers_) {
            for (int* v : {&g.first, &g.count, &g.x0, &g.y0, &g.width, &g.height}) if (!take(in, *v)) return false;
            if (g.first < 0 || g.count < 0 || g.first + g.count > size() || g.width < 0 || g.width > 8000 || g.height < 0 || g.height > 8000) return false;
            for (int i = g.first; i < g.first + g.count; ++i)
                if (places_[i].x < g.x0 || places_[i].x >= g.x0 + g.width || places_[i].y < g.y0 || places_[i].y >= g.y0 + g.height) return false;
            index(g);
        }
        if (!take(in, count) || count > 100'000) return false;
        barriers_.resize(count);
        for (Barrier& b : barriers_) {
            if (!take_text(in, b.name) || !take_text(in, b.thing) || !take(in, b.centre) || !take(in, b.from) || !take(in, b.to) || !take(in, b.probe) || !take_all(in, b.places)) return false;
            for (int32_t p : b.places) if (p < 0 || p >= size()) return false;
        }
        if (!take_all(in, lifts_)) return false;
        for (const Link& l : lifts_) if (l.from < 0 || l.from >= size() || l.to < 0 || l.to >= size()) return false;
        return true;
    };
    if (read()) { prepare(); return true; }
    *this = {};
    return false;
}

}  // namespace mka::krypt
