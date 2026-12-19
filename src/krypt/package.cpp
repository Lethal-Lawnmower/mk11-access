// SPDX-License-Identifier: GPL-3.0-only
#include "package.h"

#include <algorithm>

namespace mka::krypt {
namespace {

template <typename T> T get(const std::vector<uint8_t>& d, size_t at) {
    T v{};
    if (at <= d.size() && d.size() - at >= sizeof v) std::memcpy(&v, &d[at], sizeof v);
    return v;
}

constexpr uint32_t kMagic = 0x9E2A83C1;
constexpr size_t kLargest = size_t{1} << 30;

bool unpack_chunk(Decompress oodle, const std::vector<uint8_t>& d, size_t at, std::vector<uint8_t>& out, size_t to) {
    if (get<uint32_t>(d, at) != kMagic) return false;
    const uint64_t block = get<uint64_t>(d, at + 8), size = get<uint64_t>(d, at + 24);
    if (!block || size > kLargest || to > kLargest) return false;
    const size_t count = (size + block - 1) / block;
    if (count > d.size() / 16) return false;
    if (out.size() < to + size) out.resize(to + size);
    size_t in = at + 32 + 16 * count;
    for (size_t i = 0; i < count; ++i) {
        const uint64_t packed = get<uint64_t>(d, at + 32 + 16 * i), plain = get<uint64_t>(d, at + 40 + 16 * i);
        if (in > d.size() || packed > d.size() - in || plain > out.size() - to) return false;
        if (packed == plain) std::memcpy(&out[to], &d[in], plain);
        else if (oodle(&d[in], packed, &out[to], plain, 1, 0, 0, nullptr, 0, nullptr, nullptr, nullptr, 0, 3) != static_cast<int64_t>(plain)) return false;
        in += packed;
        to += plain;
    }
    return true;
}

}  // namespace

std::vector<uint8_t> unpack_package(const std::vector<uint8_t>& d, Decompress oodle) {
    const uint32_t sections = get<uint32_t>(d, 0x68);
    if (get<uint32_t>(d, 0) != kMagic || !sections || sections >= 64) return {};
    std::vector<uint8_t> out(d.begin(), d.begin() + std::min<size_t>(0x400, d.size()));
    size_t at = 0x6C;
    for (uint32_t s = 0; s < sections; ++s) {
        const uint32_t letters = get<uint32_t>(d, at);
        if (letters > 200 || at + letters + 40 > d.size()) return {};
        const std::string_view name(reinterpret_cast<const char*>(&d[at + 4]), letters ? letters - 1 : 0);
        at += 4 + letters + 32;
        const uint32_t chunks = get<uint32_t>(d, at);
        at += 4;
        if (chunks > d.size() / 32) return {};
        // Pictures and sounds are not needed.
        for (uint32_t i = 0; i < chunks; ++i, at += 32)
            if (name.find("BulkData") == std::string_view::npos && !unpack_chunk(oodle, d, get<uint64_t>(d, at + 16), out, get<uint64_t>(d, at))) return {};
    }
    return out;
}

Package::Package(std::vector<uint8_t> image) : image_(std::move(image)) {
    const uint32_t names = get<uint32_t>(0x28), objects = get<uint32_t>(0x34), imports = get<uint32_t>(0x40);
    size_t at = get<uint64_t>(0x2C);
    const uint64_t objects_at = get<uint64_t>(0x38), imports_at = get<uint64_t>(0x44);
    if (names > 1 << 22 || objects > 1 << 22 || imports > 1 << 22 || objects_at + uint64_t{76} * objects > image_.size() || imports_at > image_.size()) return;
    names_.reserve(names);
    for (uint32_t i = 0; i < names; ++i) {
        const int32_t size = get<int32_t>(at);
        if (size < 1 || at + 4 + size > image_.size()) return;
        names_.emplace_back(reinterpret_cast<const char*>(&image_[at + 4]), size - 1);
        at += 4 + size;
    }
    const size_t step = imports ? (objects_at - imports_at) / imports : 20;
    for (uint32_t i = 0; i < imports; ++i) import_names_.push_back(get<int32_t>(imports_at + step * i + 4));
    objects_.reserve(objects);
    for (uint32_t i = 0; i < objects; ++i) {
        const size_t e = objects_at + size_t{76} * i;
        const Object o = {get<int32_t>(e), get<int32_t>(e + 4), get<int32_t>(e + 8), get<int32_t>(e + 12), get<uint32_t>(e + 0x34), get<uint64_t>(e + 0x38)};
        if (o.name < 0 || o.name >= static_cast<int32_t>(names) || o.outer > static_cast<int32_t>(objects) || o.offset > image_.size() || o.size > image_.size() - o.offset) return;
        objects_.push_back(o);
    }
    good_ = objects > 0;
}

std::string Package::full_name(int i) const {
    const Object& o = object(i);
    return std::string(names_[o.name]) + (o.number ? "_" + std::to_string(o.number - 1) : "");
}

std::string Package::path(int i) const {
    std::string out;
    for (int depth = 0; i > 0 && depth < 32; i = object(i).outer, ++depth) out = full_name(i) + (out.empty() ? "" : "." + out);
    return out;
}

std::string_view Package::reference(int32_t link) const {
    if (link > 0 && link <= count()) return name(link);
    const size_t import = static_cast<size_t>(-static_cast<int64_t>(link) - 1);
    if (link < 0 && import < import_names_.size() && import_names_[import] >= 0 && import_names_[import] < static_cast<int32_t>(names_.size())) return names_[import_names_[import]];
    return {};
}

bool Package::name_at(size_t at, std::string_view& out) const {
    const int32_t i = get<int32_t>(at);
    if (i < 0 || i >= static_cast<int32_t>(names_.size())) return false;
    out = names_[i];
    return true;
}

bool Package::list(size_t& at, size_t end, Properties& out) const {
    while (at < end) {
        Property p;
        if (!name_at(at, p.name)) return false;
        at += 8;
        if (p.name == "None") return true;
        if (!name_at(at, p.type)) return false;
        p.size = get<int32_t>(at + 8);
        at += 16;
        if (p.type == "StructProperty") {
            if (!name_at(at, p.structure)) return false;
            at += 8;
        } else if (p.type == "BoolProperty" && !p.size) p.size = 4;
        if (p.size < 0 || at + p.size > end) return false;
        p.at = at;
        at += p.size;
        out.push_back(p);
    }
    return true;
}

Properties Package::properties(int i) const {
    const Object& o = object(i);
    Properties out;
    size_t at = o.offset;
    if (!list(at, at + o.size, out)) out.clear();
    return out;
}

const Property* Package::find(const Properties& list, std::string_view name) {
    for (const Property& p : list) if (p.name == name) return &p;
    return nullptr;
}
int32_t Package::link(const Properties& list, std::string_view name) const { const Property* p = find(list, name); return p && p->size == 4 ? get<int32_t>(p->at) : 0; }
float Package::number(const Properties& list, std::string_view name, float otherwise) const { const Property* p = find(list, name); return p && p->size == 4 ? get<float>(p->at) : otherwise; }
bool Package::flag(const Properties& list, std::string_view name, bool otherwise) const { const Property* p = find(list, name); return p ? get<uint8_t>(p->at) != 0 : otherwise; }
Vec3 Package::vector(const Properties& list, std::string_view name, Vec3 otherwise) const {
    const Property* p = find(list, name);
    return p && p->size == 12 ? Vec3{get<float>(p->at), get<float>(p->at + 4), get<float>(p->at + 8)} : otherwise;
}
Vec3 Package::angles(const Properties& list, std::string_view name) const {
    const Property* p = find(list, name);
    return p && p->size == 12 ? Vec3{double(get<int32_t>(p->at)), double(get<int32_t>(p->at + 4)), double(get<int32_t>(p->at + 8))} : Vec3{};
}
std::string_view Package::text_name(const Properties& list, std::string_view name) const {
    const Property* p = find(list, name);
    std::string_view out;
    if (p && p->size == 8) name_at(p->at, out);
    return out;
}
std::vector<int32_t> Package::links(const Properties& list, std::string_view name) const {
    const Property* p = find(list, name);
    std::vector<int32_t> out;
    if (!p || p->type != "ArrayProperty" || p->size < 4) return out;
    const int32_t count = get<int32_t>(p->at);
    if (count <= 0 || int64_t{count} * 4 + 4 != p->size) return out;
    for (int32_t i = 0; i < count; ++i) out.push_back(get<int32_t>(p->at + 4 + 4 * i));
    return out;
}
std::vector<Properties> Package::lists(const Properties& list, std::string_view name) const {
    const Property* p = find(list, name);
    std::vector<Properties> out;
    if (!p || p->type != "ArrayProperty" || p->size < 4) return out;
    const int32_t count = get<int32_t>(p->at);
    size_t at = p->at + 4;
    const size_t end = p->at + p->size;
    if (count <= 0 || count > p->size) return out;
    for (int32_t i = 0; i < count; ++i) {
        Properties one;
        if (!this->list(at, end, one)) return {};
        out.push_back(std::move(one));
    }
    if (at != end) out.clear();
    return out;
}
Properties Package::inner(const Properties& list, std::string_view name) const {
    const Property* p = find(list, name);
    Properties out;
    if (!p || p->type != "StructProperty") return out;
    size_t at = p->at;
    if (!this->list(at, at + p->size, out)) out.clear();
    return out;
}
int Package::name_index(std::string_view name) const {
    const auto found = std::find(names_.begin(), names_.end(), name);
    return found == names_.end() ? -1 : static_cast<int>(found - names_.begin());
}

}  // namespace mka::krypt
