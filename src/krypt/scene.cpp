// SPDX-License-Identifier: GPL-3.0-only
#include "scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <set>
#include <string_view>

#include "havok_tag.h"
#include "kinds.h"

namespace mka::krypt {
namespace {

// Rows are the rotated axes: a point p becomes p times the matrix, then plus `move`.
struct Placement {
    double m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Vec3 move;
    Vec3 operator()(const Vec3& p) const {
        return {p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + move.x, p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + move.y, p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + move.z};
    }
};

// Pitch, yaw and roll with 65536 for a full turn, as in the engine. The scale comes first.
Placement placement(const Vec3& scale, const Vec3& angles, const Vec3& move) {
    constexpr double kTurn = 2 * std::numbers::pi / 65536;
    const double cp = std::cos(angles.x * kTurn), sp = std::sin(angles.x * kTurn), cy = std::cos(angles.y * kTurn), sy = std::sin(angles.y * kTurn), cr = std::cos(angles.z * kTurn), sr = std::sin(angles.z * kTurn);
    const double r[3][3] = {{cp * cy, cp * sy, sp}, {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp}, {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
    const double s[3] = {scale.x, scale.y, scale.z};
    Placement p;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) p.m[i][j] = s[i] * r[i][j];
    p.move = move;
    return p;
}

Vec3 times(const Vec3& v, double k) { return {v.x * k, v.y * k, v.z * k}; }

using Home = std::pair<const Package*, int>;

class World {
public:
    explicit World(const std::vector<const Package*>& packages) {
        for (const Package* p : packages)
            for (int i = 1; i <= p->count(); ++i) {
                const std::string_view kind = p->kind(i);
                if (kind == "RigidBodyAsset") shape_homes_.emplace(p->full_name(i), Home(p, i));
                else if (kind == "StaticMesh") mesh_homes_.emplace(p->full_name(i), Home(p, i));
            }
    }
    Home shape_home(const Package* p, int32_t link) const { return home(shape_homes_, p, link); }
    Home mesh_home(const Package* p, int32_t link) const { return home(mesh_homes_, p, link); }
    const std::vector<float>& shape(const Home& h) {
        const auto [at, fresh] = shapes_.try_emplace(h);
        if (fresh) {
            const Package::Object& o = h.first->object(h.second);
            const uint8_t* const d = h.first->image().data() + o.offset;
            const std::string_view view(reinterpret_cast<const char*>(d), o.size);
            const size_t tag = view.find("TAG0");
            if (tag != view.npos && tag >= 4) at->second = shape_triangles(d + tag - 4, o.size - tag + 4);
            for (float& v : at->second) v *= 100;
        }
        return at->second;
    }
private:
    static Home home(const std::map<std::string, Home>& homes, const Package* p, int32_t link) {
        if (link > 0) return {p, link};
        const auto found = link ? homes.find(std::string(p->reference(link))) : homes.end();
        return found == homes.end() ? Home{} : found->second;
    }
    std::map<std::string, Home> shape_homes_, mesh_homes_;
    std::map<Home, std::vector<float>> shapes_;
};

template <typename Put> std::vector<float> placed(const std::vector<float>& points, Put put) {
    std::vector<float> out(points.size());
    for (size_t i = 0; i + 2 < points.size(); i += 3) {
        const Vec3 q = put(Vec3{points[i], points[i + 1], points[i + 2]});
        out[i] = static_cast<float>(q.x), out[i + 1] = static_cast<float>(q.y), out[i + 2] = static_cast<float>(q.z);
    }
    return out;
}

// The sublevel of an object: its outermost object.
int32_t outermost(const Package& p, int i) { while (p.object(i).outer > 0) i = p.object(i).outer; return i; }

// Plain pieces of the level that its events show, hide or stop from being solid, mostly the doors of lifts.
std::set<int32_t> switched(const Package& p) {
    std::set<int32_t> out;
    for (int i = 1; i <= p.count(); ++i) {
        const std::string_view kind = p.kind(i);
        const bool script = kind == "MKSeqAct_RunScript";
        if (!script && kind != "SeqAct_ToggleHidden" && kind != "MK11SeqAct_KryptToggleCollision") continue;
        const Properties action = p.properties(i);
        if (script) {
            const Property* f = Package::find(action, "Function");
            std::string_view name;
            if (f && f->type == "NameProperty") name = p.text_name(action, "Function");
            else if (f && f->type == "StrProperty" && f->size > 5) name = {reinterpret_cast<const char*>(&p.image()[f->at + 4]), size_t(f->size) - 5};
            if (name != "DisableKryptCollision" && name != "EnableKryptCollision") continue;
        }
        if (const int32_t direct = p.link(action, "ObjParam"); direct > 0) out.insert(direct);
        for (int32_t o : p.links(action, "ObjParam")) if (o > 0) out.insert(o);
        for (const Properties& l : p.lists(action, "VariableLinks"))
            for (int32_t v : p.links(l, "LinkedVariables")) {
                if (v <= 0 || v > p.count()) continue;
                const Properties variable = p.properties(v);
                if (const int32_t o = p.link(variable, "ObjValue"); o > 0) out.insert(o);
                for (int32_t o : p.links(variable, "ObjList")) if (o > 0) out.insert(o);
            }
    }
    return out;
}

void own_bodies(World& world, const Package& p, const std::set<int32_t>& levels, std::vector<Body>& out) {
    const std::set<int32_t> moving = switched(p);
    for (int i = 1; i <= p.count(); ++i) {
        const std::string_view kind = p.kind(i);
        if (kind.size() < 5 || kind.substr(kind.size() - 5) != "Actor" || !levels.count(outermost(p, i))) continue;
        const Properties actor = p.properties(i);
        if (p.flag(actor, "bIgnoreRigidBodyAsset")) continue;
        Properties rigid;
        int32_t mesh = 0;
        bool has_rigid = false;
        std::string_view thing;
        for (int32_t c : p.links(actor, "Components")) {
            if (c <= 0 || c > p.count()) continue;
            const std::string_view part = p.kind(c);
            if (part == "RigidBodyComponent" && !has_rigid) has_rigid = true, rigid = p.properties(c);
            else if (part == "StaticMeshComponent" && !mesh) mesh = p.link(p.properties(c), "StaticMesh");
            else if (part == "MK11KryptComponent") thing = p.text_name(p.inner(p.properties(c), "ComponentData"), "VisualAssetType");
        }
        if (!has_rigid || !mesh || p.flag(rigid, "DisablePhysicsAsset")) continue;
        const Package* at = &p;
        int32_t link = p.link(actor, "RigidBodyOverride");
        if (!link) {
            const Home home = world.mesh_home(&p, mesh);
            if (!home.first) continue;
            at = home.first;
            link = at->link(at->properties(home.second), "RigidBodySetup");
        }
        const Home home = world.shape_home(at, link);
        if (!home.first) continue;  // a body without a shape stops nothing
        const auto chosen = p.lists(rigid, "CollisionFlagCollection");
        const Package& flags_of = chosen.empty() ? *home.first : p;
        const Properties flags = chosen.empty() ? flags_of.inner(flags_of.properties(home.second), "CollisionFlags") : chosen[0];
        if (!flags_of.flag(flags, "bCollidesWithCharacter") && !flags_of.flag(flags, "bCollidesWithDefault", true)) continue;
        const Placement part = placement(times(p.vector(rigid, "Scale3D", {1, 1, 1}), p.number(rigid, "Scale", 1)), p.angles(rigid, "Rotation"), p.vector(rigid, "Translation", {}));
        const Placement whole = placement(times(p.vector(actor, "DrawScale3D", {1, 1, 1}), p.number(actor, "DrawScale", 1)), p.angles(actor, "Rotation"), p.vector(actor, "Location", {}));
        const Vec3 pivot = p.vector(actor, "PrePivot", {});
        Body body;
        body.moves = kind.find("Krypt") != kind.npos || kind == "InterpActor" || moving.count(i);
        if (body.moves) body.name = p.full_name(outermost(p, i)) + ".." + p.full_name(i);
        body.thing = thing.empty() ? home.first->full_name(home.second) : std::string(thing);
        body.triangles = placed(world.shape(home), [&](const Vec3& v) { const Vec3 q = part(v); return whole({q.x - pivot.x, q.y - pivot.y, q.z - pivot.z}); });
        if (!body.triangles.empty()) out.push_back(std::move(body));
    }
}

// Most walls and floors were merged when the level was built: a map in the data of each Level.
// Key: what it belongs to and stops. Value: shape, scale and matrix of each piece; the matrix has its w column first.
void merged_bodies(World& world, const Package& p, const std::set<int32_t>& levels, std::vector<Body>& out) {
    const int32_t head[4] = {p.name_index("CombineStaticRigidbodyInfo"), 0, p.name_index("MapProperty"), 0};
    if (head[0] < 0 || head[2] < 0) return;
    const std::string_view image(reinterpret_cast<const char*>(p.image().data()), p.image().size()), wanted(reinterpret_cast<const char*>(head), sizeof head);
    for (int i = 1; i <= p.count(); ++i) {
        if (p.kind(i) != "Level" || !levels.count(outermost(p, i))) continue;
        const Package::Object& o = p.object(i);
        const size_t found = image.substr(o.offset, o.size).find(wanted);
        if (found == image.npos) continue;
        const size_t start = o.offset + found + 16, end = start + 8 + p.get<int32_t>(start);
        size_t at = start + 12;
        if (end > o.offset + o.size) continue;
        for (int32_t n = p.get<int32_t>(start + 8); n > 0; --n) {
            at += 4;
            Properties fields;
            if (!p.list(at, end, fields)) break;
            for (const Properties& entry : p.lists(fields, "RigidbodyInfo")) {
                const Home home = world.shape_home(&p, p.link(entry, "RigidBodyAsset"));
                const Property* matrix = Package::find(entry, "Transform");
                if (!home.first || !matrix || matrix->size != 64) continue;
                const Vec3 scale = p.vector(entry, "Scale", {1, 1, 1});
                const double s[3] = {scale.x, scale.y, scale.z};
                Placement place;
                for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) place.m[r][c] = s[r] * p.get<float>(matrix->at + 16 * r + 4 * c + 4);
                place.move = {p.get<float>(matrix->at + 52), p.get<float>(matrix->at + 56), p.get<float>(matrix->at + 60)};
                Body body;
                body.triangles = placed(world.shape(home), place);
                if (!body.triangles.empty()) out.push_back(std::move(body));
            }
        }
    }
}

// The merged walls can hold a copy of a piece that events switch off. It must not count as a fixed wall.
void drop_copies(std::vector<Body>& bodies) {
    using Box = std::array<float, 6>;
    const auto box = [](const Body& b) {
        Box out = {1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
        for (size_t i = 0; i < b.triangles.size(); ++i) out[i % 3] = std::min(out[i % 3], b.triangles[i]), out[i % 3 + 3] = std::max(out[i % 3 + 3], b.triangles[i]);
        return out;
    };
    std::vector<Box> moving;
    for (const Body& b : bodies) if (b.moves) moving.push_back(box(b));
    std::erase_if(bodies, [&](const Body& b) {
        if (b.moves) return false;
        const Box one = box(b);
        return std::any_of(moving.begin(), moving.end(), [&](const Box& other) {
            for (int k = 0; k < 6; ++k) if (std::fabs(one[k] - other[k]) > 1) return false;
            return true;
        });
    });
}

}  // namespace

std::vector<Body> read_scene(const std::vector<const Package*>& packages, const std::vector<std::string>& areas) {
    World world(packages);
    std::vector<Body> out;
    for (const Package* p : packages) {
        std::set<int32_t> levels;  // "Krypt_STI_CY_Art" and so on
        for (int i = 1; i <= p->count(); ++i)
            if (p->object(i).outer == 0) {
                const std::string name = p->full_name(i);
                const std::string area = name.rfind("Krypt_STI_", 0) == 0 ? name.substr(10, 2) : "";
                if (std::find(areas.begin(), areas.end(), area) != areas.end()) levels.insert(i);
            }
        own_bodies(world, *p, levels, out);
        merged_bodies(world, *p, levels, out);
    }
    drop_copies(out);
    return out;
}

std::vector<Mark> read_places(const Package& p) {
    std::vector<Mark> out;
    for (int i = 1; i <= p.count(); ++i) {
        if (p.kind(i) != "MK11KryptVolumeActor") continue;
        const Properties actor = p.properties(i), call = p.inner(actor, "ScriptCallbackOnEnter");
        const Property *function = Package::find(call, "FunctionName"), *words = Package::find(call, "StringParams");
        if (!function || !words || words->size < 10) continue;
        const std::string_view all(reinterpret_cast<const char*>(p.image().data()), p.image().size());
        const bool reveals = function->type == "NameProperty" ? p.text_name(call, "FunctionName") == "RevealFOWLocation"
                                                              : all.substr(function->at, function->size).find("RevealFOWLocation") != std::string_view::npos;
        const int32_t letters = p.get<int32_t>(words->at + 4);  // the first text of the array
        if (!reveals || letters < 2 || letters + 8 > words->size) continue;
        // The middle of the box, which is often not where the actor is.
        const Vec3 pivot = p.vector(actor, "PrePivot", {});
        const Placement place = placement(times(p.vector(actor, "DrawScale3D", {1, 1, 1}), p.number(actor, "DrawScale", 1)), p.angles(actor, "Rotation"), p.vector(actor, "Location", {}));
        Vec3 low = {1e9, 1e9, 1e9}, high = {-1e9, -1e9, -1e9};
        const auto inside = [&](const Properties& of, const char* name) { const int32_t link = p.link(of, name); return link > 0 && link <= p.count() ? p.properties(link) : Properties{}; };
        for (const Properties& side : p.lists(inside(inside(actor, "Brush"), "Polys"), "Element")) {
            const Property* corners = Package::find(side, "Vertices");
            for (int32_t c = 4; corners && c + 12 <= corners->size; c += 12) {
                const size_t at = corners->at + c;
                const Vec3 q = place({p.get<float>(at) - pivot.x, p.get<float>(at + 4) - pivot.y, p.get<float>(at + 8) - pivot.z});
                low = {std::min(low.x, q.x), std::min(low.y, q.y), std::min(low.z, q.z)}, high = {std::max(high.x, q.x), std::max(high.y, q.y), std::max(high.z, q.z)};
            }
        }
        if (low.x > high.x) continue;
        const Vec3 at = times({low.x + high.x, low.y + high.y, low.z + high.z}, 0.5);
        out.push_back({std::string(all.substr(words->at + 8, letters - 1)), static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)});
    }
    return out;
}

std::vector<Mark> read_hazards(const Package& p) {
    std::vector<Mark> out;
    for (int i = 1; i <= p.count(); ++i) {
        const std::string_view kind = p.kind(i);
        if (kind.size() < 5 || kind.substr(kind.size() - 5) != "Actor" || kind.find("Krypt") == kind.npos) continue;
        const Properties actor = p.properties(i);
        const std::string_view thing = p.text_name(p.inner(p.properties(std::clamp(p.link(actor, "KryptComponent"), 1, p.count())), "ComponentData"), "VisualAssetType");
        if (!is_hazard(thing)) continue;
        const Vec3 at = p.vector(actor, "Location", {});
        out.push_back({std::string(thing), static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)});
    }
    return out;
}

}  // namespace mka::krypt
