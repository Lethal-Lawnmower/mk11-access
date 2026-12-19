// SPDX-License-Identifier: GPL-3.0-only
#include "havok_tag.h"

#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

namespace mka::krypt {
namespace {

using Point = std::array<double, 3>;
struct Failed : std::runtime_error { using std::runtime_error::runtime_error; };

struct Type {
    struct Field { std::string_view name; uint32_t offset; const Type* type; };
    std::string_view name;
    const Type *parent = nullptr, *sub = nullptr;
    uint32_t format = 0, size = 0;
    std::vector<Field> fields;
};

class File;
// A place in the file together with the type it has.
struct Value {
    const File* file = nullptr;
    const Type* type = nullptr;
    size_t at = 0;
    Value operator[](const char* field) const;
    uint64_t whole() const;
    double real() const;
    Value follow() const;                     // what a pointer points to; no type if it is null
    std::vector<Value> all() const;           // elements of an array, of fixed length or not
    explicit operator bool() const { return type != nullptr; }
};

class File {
public:
    File(const uint8_t* data, size_t size) : d_(data), size_(size) {
        walk(0, size, 0);
        const auto names = text("TSTR", "TST1"), fields = text("FSTR", "FST1");
        Reader r = reader("TNA1", "TNAM");
        types_.resize(bounded(r(), 1 << 16));
        const auto type = [&](uint64_t i) -> Type* { if (i >= types_.size()) throw Failed("type"); return i ? &types_[i] : nullptr; };
        const auto pick = [](const std::vector<std::string_view>& from, uint64_t i) { if (i >= from.size()) throw Failed("text"); return from[i]; };
        for (size_t i = 1; i < types_.size(); ++i) {
            types_[i].name = pick(names, r());
            for (uint64_t n = bounded(r(), 64); n; --n) { r(); r(); }
        }
        r = reader("TBDY", "TBOD");
        while (r.at < r.end) {
            Type* const t = type(r());
            if (!t) continue;
            t->parent = type(r());
            const uint64_t flags = r();
            if (flags & 1) t->format = static_cast<uint32_t>(r());
            if (flags & 2) t->sub = type(r());
            if (flags & 4) r();
            if (flags & 8) { t->size = static_cast<uint32_t>(r()); r(); }
            if (flags & 0x10) r();
            if (flags & 0x20)
                for (uint64_t n = r() & 0xFFFF; n; --n) {
                    Type::Field f;
                    f.name = pick(fields, r());
                    r();
                    f.offset = static_cast<uint32_t>(r());
                    f.type = type(r());
                    t->fields.push_back(f);
                }
            if (flags & 0x40) for (uint64_t n = bounded(r(), 1 << 12); n; --n) { r(); r(); }
            if (flags & 0x80) r();
        }
        base_ = part("DATA").first;
    }
    template <typename T> T get(size_t at) const { if (at > size_ || size_ - at < sizeof(T)) throw Failed("end of file"); T v; std::memcpy(&v, d_ + at, sizeof v); return v; }
    struct Item { const Type* type; size_t at; uint32_t count; };
    Item item(uint32_t i) const {
        const auto [from, to] = part("ITEM");
        if (from + size_t{12} * i + 12 > to) throw Failed("item");
        const uint32_t head = get<uint32_t>(from + 12 * i), t = head & 0xFFFFFF;
        if (t >= types_.size()) throw Failed("item type");
        return {&types_[t], base_ + get<uint32_t>(from + 12 * i + 4), get<uint32_t>(from + 12 * i + 8)};
    }
    Value root() const { const Item i = item(1); return {this, i.type, i.at}; }
    static const Type* kind(const Type* t) { while (t && !t->format) t = t->parent; return t; }
    static uint32_t size_of(const Type* t) { for (; t; t = t->parent) if (t->size) return t->size; return 0; }
private:
    // Numbers of 1 to 9 bytes; the leading bits give the length.
    struct Reader {
        const File* file; size_t at, end;
        uint64_t operator()() {
            const uint8_t b = file->get<uint8_t>(at);
            int n; uint64_t v;
            if (b < 0x80) n = 1, v = b;
            else if (b < 0xC0) n = 2, v = b & 0x3F;
            else if (b < 0xE0) n = 3, v = b & 0x1F;
            else if (b < 0xE8) n = 4, v = b & 7;
            else if (b < 0xF0) n = 5, v = b & 7;
            else if (b < 0xF8) n = 8, v = b & 7;
            else if (b == 0xF8) n = 6, v = 0;
            else n = 9, v = 0;
            for (int i = 1; i < n; ++i) v = v << 8 | file->get<uint8_t>(at + i);
            at += n;
            return v;
        }
    };
    static uint64_t bounded(uint64_t v, uint64_t most) { if (v > most) throw Failed("number"); return v; }
    void walk(size_t at, size_t end, int depth) {
        while (at + 8 <= end) {
            const uint8_t* h = d_ + at;
            const size_t size = (uint32_t{h[0]} << 24 | h[1] << 16 | h[2] << 8 | h[3]) & 0x3FFFFFFF;
            if (size < 8 || size > end - at) return;
            const std::string tag(reinterpret_cast<const char*>(h + 4), 4);
            parts_[tag] = {at + 8, at + size};
            if (depth < 4 && (tag == "TAG0" || tag == "TYPE" || tag == "INDX")) walk(at + 8, at + size, depth + 1);
            at += size;
        }
    }
    std::pair<size_t, size_t> part(const char* tag) const { const auto p = parts_.find(tag); if (p == parts_.end()) throw Failed(tag); return p->second; }
    Reader reader(const char* tag, const char* other) const { const auto p = part(parts_.count(tag) ? tag : other); return {this, p.first, p.second}; }
    std::vector<std::string_view> text(const char* tag, const char* other) const {
        const auto [from, to] = part(parts_.count(tag) ? tag : other);
        std::vector<std::string_view> out;
        for (size_t at = from; at < to;) {
            const size_t length = strnlen(reinterpret_cast<const char*>(d_ + at), to - at);
            out.emplace_back(reinterpret_cast<const char*>(d_ + at), length);
            at += length + 1;
        }
        return out;
    }
    const uint8_t* d_;
    size_t size_, base_ = 0;
    std::map<std::string, std::pair<size_t, size_t>> parts_;
    std::vector<Type> types_;
};

Value Value::operator[](const char* field) const {
    const Type* k = File::kind(type);
    if (k && (k->format & 0x1F) == 6) {  // through a pointer
        const Value target = follow();
        if (!target) throw Failed(field);
        return target[field];
    }
    for (const Type* t = type; t; t = t->parent)
        for (const Type::Field& f : t->fields) if (f.name == field) return {file, f.type, at + f.offset};
    throw Failed(field);
}
uint64_t Value::whole() const {
    switch (File::size_of(type)) {
        case 1: return file->get<uint8_t>(at);
        case 2: return file->get<uint16_t>(at);
        case 4: return file->get<uint32_t>(at);
        case 8: return file->get<uint64_t>(at);
    }
    throw Failed("whole number");
}
double Value::real() const {
    const uint32_t size = File::size_of(type);
    if (size == 4) return file->get<float>(at);
    if (size != 2) throw Failed("real number");
    const uint32_t bits = uint32_t{file->get<uint16_t>(at)} << 16;  // the upper half of a float
    float v;
    std::memcpy(&v, &bits, 4);
    return v;
}
Value Value::follow() const {
    const uint32_t i = file->get<uint32_t>(at);
    if (!i) return {};
    const File::Item item = file->item(i);
    return {file, item.type, item.at};
}
std::vector<Value> Value::all() const {
    const Type* k = File::kind(type);
    if (!k || (k->format & 0x1F) != 8) throw Failed("array");
    std::vector<Value> out;
    if (k->format & 0x20) {  // fixed length
        const uint32_t step = File::size_of(k->sub);
        for (uint32_t i = 0; i < k->format >> 8; ++i) out.push_back({file, k->sub, at + size_t{step} * i});
    } else if (const uint32_t i = file->get<uint32_t>(at)) {
        const File::Item item = file->item(i);
        const uint32_t step = File::size_of(item.type);
        if (!step || item.count > 50'000'000) throw Failed("array length");
        for (uint32_t n = 0; n < item.count; ++n) out.push_back({file, item.type, item.at + size_t{step} * n});
    }
    return out;
}

Point point(const Value& v) { const auto a = v.all(); if (a.size() < 3) throw Failed("point"); return {a[0].real(), a[1].real(), a[2].real()}; }

using Triangles = std::vector<std::array<Point, 3>>;

// Each section packs its own corners into 11, 11 and 10 bits; corners shared between sections have 21, 21 and 22
// bits over the whole mesh. A primitive is a quad, or a triangle if the last two corners are the same.
void mesh(const Value& shape, Triangles& out) {
    const Value tree = shape["data"]["meshTree"];
    const Point low = point(tree["domain"]["min"]), high = point(tree["domain"]["max"]);
    Point step;
    for (int i = 0; i < 3; ++i) step[i] = (high[i] - low[i]) / ((1 << (i == 2 ? 22 : 21)) - 1);
    const auto shared = tree["sharedVertices"].all(), shared_index = tree["sharedVerticesIndex"].all(), packed = tree["packedVertices"].all(), primitives = tree["primitives"].all();
    for (const Value& s : tree["sections"].all()) {
        const auto parms = s["codecParms"].all();
        if (parms.size() < 6) throw Failed("codecParms");
        double c[6];
        for (int i = 0; i < 6; ++i) c[i] = parms[i].real();
        const size_t own = s["numPackedVertices"].whole(), first = s["firstPackedVertexIndex"].whole(), first_shared = s["firstSharedVertexIndex"].whole();
        const auto corner = [&](uint64_t i) -> Point {
            if (i < own) {
                const uint64_t v = packed.at(first + i).whole();
                return {c[0] + (v & 0x7FF) * c[3], c[1] + (v >> 11 & 0x7FF) * c[4], c[2] + (v >> 22) * c[5]};
            }
            const uint64_t v = shared.at(shared_index.at(first_shared + i - own).whole()).whole();
            return {low[0] + (v & 0x1FFFFF) * step[0], low[1] + (v >> 21 & 0x1FFFFF) * step[1], low[2] + (v >> 42) * step[2]};
        };
        const size_t from = s["firstPrimitiveIndex"].whole(), count = s["numPrimitives"].whole();
        for (size_t k = from; k < from + count; ++k) {
            const auto i = primitives.at(k)["indices"].all();
            const uint64_t a = i.at(0).whole(), b = i.at(1).whole(), e = i.at(2).whole(), f = i.at(3).whole();
            if (a == 0xDE && b == 0xAD && e == 0xDE && f == 0xAD) continue;
            out.push_back({corner(a), corner(b), corner(e)});
            if (e != f) out.push_back({corner(a), corner(e), corner(f)});
        }
    }
}

void sphere(const Point& centre, double radius, Triangles& out) {
    constexpr int kRings = 6, kSides = 12;
    const auto p = [&](int i, int j) -> Point {
        const double a = std::numbers::pi * i / kRings, b = 2 * std::numbers::pi * j / kSides;
        return {centre[0] + radius * std::sin(a) * std::cos(b), centre[1] + radius * std::sin(a) * std::sin(b), centre[2] + radius * std::cos(a)};
    };
    for (int i = 0; i < kRings; ++i)
        for (int j = 0; j < kSides; ++j) {
            if (i) out.push_back({p(i, j), p(i + 1, j), p(i, j + 1)});
            if (i < kRings - 1) out.push_back({p(i + 1, j), p(i + 1, j + 1), p(i, j + 1)});
        }
}

void triangles(const Value& shape, Triangles& out, int depth) {
    if (!shape || depth > 8) throw Failed("shape");
    const std::string_view name = shape.type->name;
    if (name == "hknpCompressedMeshShape") return mesh(shape, out);
    if (name == "hknpSphereShape") return sphere(point(shape["vertices"].all().at(0)), shape["convexRadius"].real(), out);
    if (name == "hknpCompoundShape") {
        for (const Value& e : shape["instances"]["elements"].all()) {
            if (e["isEmpty"].whole()) continue;
            const auto t = e["transform"].all(), s = e["scale"].all();
            Triangles part;
            triangles(e["shape"].follow(), part, depth + 1);
            for (auto& tri : part) {
                for (Point& p : tri) {
                    Point q;
                    for (int i = 0; i < 3; ++i) q[i] = t.at(i).real() * p[0] * s.at(0).real() + t.at(4 + i).real() * p[1] * s.at(1).real() + t.at(8 + i).real() * p[2] * s.at(2).real() + t.at(12 + i).real();
                    p = q;
                }
                out.push_back(tri);
            }
        }
        return;
    }
    // Box, cylinder and other convex shapes.
    const auto corners = shape["vertices"].all(), indices = shape["indices"].all();
    for (const Value& face : shape["faces"].all()) {
        const size_t first = face["firstIndex"].whole(), count = face["numIndices"].whole();
        const auto corner = [&](size_t i) { return point(corners.at(indices.at(first + i).whole())); };
        for (size_t i = 1; i + 1 < count; ++i) out.push_back({corner(0), corner(i), corner(i + 1)});
    }
}

}  // namespace

std::vector<float> shape_triangles(const uint8_t* data, size_t size) {
    std::vector<float> out;
    try {
        const File file(data, size);
        const auto bodies = file.root()["bodyCinfos"].all();
        Triangles found;
        triangles(bodies.at(0)["shape"].follow(), found, 0);
        out.reserve(found.size() * 9);
        for (const auto& t : found) for (const Point& p : t) for (double v : p) out.push_back(static_cast<float>(v));
    } catch (const std::exception&) {
        out.clear();
    }
    return out;
}

}  // namespace mka::krypt
