// SPDX-License-Identifier: GPL-3.0-only
// Reads the game's level packages: unpacking, the list of objects and their named properties.
// The same as tools/unpack.cpp, tools/packages.py and tools/properties.py, for use inside the mod.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace mka::krypt {

// OodleLZ_Decompress of the game's own oo2core_5_win64.dll.
using Decompress = int64_t (*)(const void*, int64_t, void*, int64_t, int, int, int, void*, int64_t, void*, void*, void*, int64_t, int);
// A packed package file as a plain image; empty if anything is not as expected.
std::vector<uint8_t> unpack_package(const std::vector<uint8_t>& file, Decompress oodle);

struct Vec3 { double x = 0, y = 0, z = 0; };

// One named property. `at` is the place of its value in the image.
struct Property { std::string_view name, type, structure; size_t at = 0; int32_t size = 0; };
using Properties = std::vector<Property>;

class Package {
public:
    struct Object { int32_t kind, outer, name, number; uint32_t size; uint64_t offset; };
    explicit Package(std::vector<uint8_t> image);
    bool good() const { return good_; }
    int count() const { return static_cast<int>(objects_.size()); }
    const Object& object(int i) const { return objects_[i - 1]; }  // from 1, as in the files
    std::string_view name(int i) const { return names_[objects_[i - 1].name]; }  // without the number
    std::string full_name(int i) const;
    std::string path(int i) const;  // outer objects first, divided by dots
    std::string_view kind(int i) const { return reference(objects_[i - 1].kind); }
    std::string_view reference(int32_t link) const;  // name of an object here (above 0) or of another package (below 0)
    std::string full_reference(int32_t link) const { return link > 0 ? full_name(link) : std::string(reference(link)); }

    // Empty if it cannot be read.
    Properties properties(int i) const;
    // Reads one list; `at` ends behind it. False if it is no list of properties.
    bool list(size_t& at, size_t end, Properties& out) const;
    static const Property* find(const Properties& list, std::string_view name);
    template <typename T> T get(size_t at) const { T v{}; if (at <= image_.size() && image_.size() - at >= sizeof v) std::memcpy(&v, &image_[at], sizeof v); return v; }
    int32_t link(const Properties& list, std::string_view name) const;                       // 0 without it
    float number(const Properties& list, std::string_view name, float otherwise) const;
    bool flag(const Properties& list, std::string_view name, bool otherwise = false) const;
    Vec3 vector(const Properties& list, std::string_view name, Vec3 otherwise) const;         // three floats
    Vec3 angles(const Properties& list, std::string_view name) const;                        // three whole numbers
    std::string_view text_name(const Properties& list, std::string_view name) const;         // a name value
    std::vector<int32_t> links(const Properties& list, std::string_view name) const;         // array of objects
    std::vector<Properties> lists(const Properties& list, std::string_view name) const;      // array of structures
    Properties inner(const Properties& list, std::string_view name) const;                   // a structure
    const std::vector<uint8_t>& image() const { return image_; }
    int name_index(std::string_view name) const;
private:
    bool name_at(size_t at, std::string_view& out) const;
    std::vector<uint8_t> image_;
    std::vector<std::string_view> names_;
    std::vector<int32_t> import_names_;
    std::vector<Object> objects_;
    bool good_ = false;
};

}  // namespace mka::krypt
