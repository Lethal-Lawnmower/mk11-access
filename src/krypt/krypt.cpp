// SPDX-License-Identifier: GPL-3.0-only
// Addresses and offsets: docs/krypt-movement.md and docs/krypt-objects.md. All reading happens inside the game's own
// update of the Krypt player, so nothing is freed meanwhile.
#include "krypt.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>

#include "../audio.h"
#include "../build.h"
#include "../log.h"
#include "../memory.h"
#include "../speech.h"
#include "../tones.h"
#include "map_file.h"
#include "noises.h"
#include "spatial_sound.h"

namespace mka::krypt {
namespace {

// ---- slow work --------------------------------------------------------------

std::mutex g_work_mutex;
std::condition_variable g_work_there;
std::deque<std::function<void()>> g_work;

void later(std::function<void()> work) {
    {
        std::lock_guard lock(g_work_mutex);
        g_work.push_back(std::move(work));
    }
    g_work_there.notify_one();
}

void worker() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        std::function<void()> work;
        {
            std::unique_lock lock(g_work_mutex);
            g_work_there.wait(lock, [] { return !g_work.empty(); });
            work = std::move(g_work.front());
            g_work.pop_front();
        }
        const uint32_t begin = GetTickCount();
        try { work(); } catch (const std::exception& error) { log_write("Krypt: %s", error.what()); }
        if (const uint32_t took = GetTickCount() - begin; took > 100) log_write("Krypt: slow work took %u ms", static_cast<unsigned>(took));
    }
}

std::filesystem::path g_program, g_folder;

// ---- what the game's thread reads -------------------------------------------

struct Shared {
    std::mutex mutex;
    Live live;
    uint32_t seen = 0;                               // when the game last updated the player
    std::shared_ptr<const KryptMap> map;             // for the rays
    std::vector<uint8_t> closed;
    uint32_t closed_version = 0;
} g_shared;

template <typename T> bool read(uintptr_t at, T& out) { return read_bytes(at, &out, sizeof out); }

// The game's names: a number into a table, and a counter that is written behind it.
std::string game_name(uintptr_t at) {
    struct { uint32_t index, number; } name = {};
    if (!read(at, name) || name.index > 10'000'000) return {};
    const uintptr_t entry = read_pointer(read_pointer(game_slide() + build()->names) + uintptr_t{name.index} * 8);
    char text[128] = {};
    if (!entry || !read_bytes(entry + 0x10, text, sizeof text - 1)) return {};
    std::string out(text);
    for (const char c : out) if (c < 0x20 || c > 0x7E) return {};
    return name.number ? out + "_" + std::to_string(name.number - 1) : out;
}

class LiveReader {
public:
    void update(uintptr_t player, bool ray_checked);
private:
    struct Component { uintptr_t at = 0; };
    uintptr_t component_of(uintptr_t actor);
    bool read_thing(uintptr_t actor, Thing& out);
    void read_things(uintptr_t manager);
    void cast_rays(const Spot& feet);
    void note_offer(uintptr_t actor, const std::string& name);
    std::unordered_map<uintptr_t, std::string> assets_;          // names never change
    std::set<std::string> unknown_, strange_;                    // each written to the log once
    std::vector<Thing> collecting_;
    std::string offered_;
    uintptr_t manager_ = 0;
    uint32_t next_thing_ = 0, logged_ = 0;
    std::shared_ptr<const KryptMap> map_;
    std::vector<size_t> doors_;                                  // barriers that can open
    std::vector<uint8_t> closed_;
    size_t next_door_ = 0;
    bool first_round_ = true;
    int lift_at_[4] = {};
    int findable_[2] = {};                                       // objects for Kenshi's blindfold: hidden, shown
};

// The component of the Krypt's class: the class is at +60, its parent at +70.
uintptr_t LiveReader::component_of(uintptr_t actor) {
    struct { uintptr_t list; int32_t count; } components = {};
    if (!read(actor + 0x78, components) || components.count < 1 || components.count > 32) return 0;
    const uintptr_t wanted = read_pointer(game_slide() + build()->krypt_component);
    for (int i = 0; wanted && i < components.count; ++i) {
        const uintptr_t component = read_pointer(components.list + uintptr_t{8} * i);
        uintptr_t kind = component ? read_pointer(component + 0x60) : 0;
        for (int depth = 0; kind && depth < 16; ++depth, kind = read_pointer(kind + 0x70)) if (kind == wanted) return component;
    }
    return 0;
}

bool LiveReader::read_thing(uintptr_t actor, Thing& out) {
    const uintptr_t component = component_of(actor);
    if (!component) return false;
    uint32_t actor_flags = 0, flags = 0, state = 0;
    uint8_t usable = 0, opened = 0;
    if (!read(actor + 0x118, out.at) || !read(actor + 0xD8, actor_flags) || !read(component + 0xD0, flags) || !read(component + 0x148, usable) || !read(component + 0x2E0, opened) ||
        !read(component + 0x520, state)) return false;
    if (!std::isfinite(out.at.x) || !std::isfinite(out.at.y) || !std::isfinite(out.at.z)) return false;
    const uintptr_t asset = read_pointer(component + 0xA8);
    if (!asset) return false;
    const auto known = assets_.find(asset);
    const std::string kind = known != assets_.end() ? known->second : (assets_[asset] = game_name(asset + 0x80));
    out.name = game_name(component + 0x1D8);
    if (out.name.empty()) return false;
    out.kind = kind_of(kind);
    if (!out.kind.known && unknown_.insert(kind).second) log_write("Krypt: kind \"%s\" is not for the list", kind.c_str());
    const bool hidden = actor_flags & 8 && !(flags & 1u << 19);
    out.usable = !hidden && !opened && usable & 1 && state != 0;
    if (first_round_ && flags & 4 && ++findable_[out.usable] && out.usable) log_write("Krypt: for the blindfold, yet shown: %s (%s), state %u, flags %08x %08x", out.name.c_str(), kind.c_str(), (unsigned)state, (unsigned)flags, (unsigned)actor_flags);
    if (state > 1 && out.usable && strange_.insert(out.name).second) log_write("Krypt: %s (%s) is in state %u, flags %08x", out.name.c_str(), kind.c_str(), (unsigned)state, (unsigned)flags);
    return true;
}

// Some objects in every frame; the list is new when all are read.
void LiveReader::read_things(uintptr_t manager) {
    struct { uintptr_t list; int32_t count, room; } actors = {};
    if (!read(manager, actors) || actors.count < 0 || actors.count > 4096 || actors.count > actors.room) {
        static bool said = false;
        if (!said) said = true, log_write("Krypt: the list of objects makes no sense: %d of %d", actors.count, actors.room);
        return;
    }
    for (int i = 0; i < 48 && next_thing_ < static_cast<uint32_t>(actors.count); ++i, ++next_thing_) {
        Thing thing;
        const uintptr_t actor = read_pointer(actors.list + uintptr_t{8} * next_thing_);
        if (actor && read_thing(actor, thing)) collecting_.push_back(std::move(thing));
    }
    if (next_thing_ < static_cast<uint32_t>(actors.count)) return;
    if (first_round_) {
        int counts[static_cast<int>(Category::kCount)] = {}, usable = 0;
        for (const Thing& t : collecting_) if (t.usable && t.kind.known) ++usable, ++counts[static_cast<int>(t.kind.category)];
        std::string line;
        for (const int c : counts) line += " " + std::to_string(c);
        log_write("Krypt: %d objects, %u read, %d for the list, by category%s", actors.count, static_cast<unsigned>(collecting_.size()), usable, line.c_str());
        log_write("Krypt: for the blindfold: %d hidden, %d shown", findable_[0], findable_[1]);
        first_round_ = actors.count == 0;
    }
    for (size_t i = 0; i + 1 < KryptMap::lifts().size(); i += 2)  // evidence: does the lever's place follow its platform?
        for (const Thing& t : collecting_) {
            const Spot upper = KryptMap::lifts()[i].at, lower = KryptMap::lifts()[i + 1].at;
            if (t.kind.word != std::wstring_view(L"Lever") || std::hypot(t.at.x - upper.x, t.at.y - upper.y) > 60) continue;
            const int where = std::fabs(t.at.z - upper.z) < 120 ? 1 : std::fabs(t.at.z - lower.z) < 120 ? 2 : 3;
            if (where != lift_at_[i / 2]) log_write("Krypt: lift at %.0f %.0f is %s, lever at %.0f", upper.x, upper.y, where == 1 ? "up" : where == 2 ? "down" : "between", t.at.z);
            lift_at_[i / 2] = where;
        }
    auto fresh = std::make_shared<const std::vector<Thing>>(std::move(collecting_));
    collecting_.clear();
    next_thing_ = 0;
    std::lock_guard lock(g_shared.mutex);
    g_shared.live.things = std::move(fresh);
}

// The game's own short ray, the one it uses for floors: is this door still where the files have it?
void LiveReader::cast_rays(const Spot& feet) {
    using Ray = uint8_t (*)(const float* from, const float* to, uint32_t flags);
    if (doors_.empty() || !read_pointer(game_slide() + build()->ray_query)) return;
    const Ray ray = reinterpret_cast<Ray>(game_slide() + build()->krypt_ray);
    const auto& barriers = map_->walk.barriers();
    for (int rays = 0, looked = 0; rays < 3 && looked < 40; ++looked) {
        const size_t i = doors_[next_door_];
        next_door_ = (next_door_ + 1) % doors_.size();
        const Barrier& b = barriers[i];
        // Only what is surely loaded; the rest stays Unseen or keeps its last state.
        if (WalkMap::layer_at(b.centre.z) == WalkMap::layer_at(feet.z) && std::hypot(b.centre.x - feet.x, b.centre.y - feet.y) < 8000) {
            const uint8_t closed = (ray(&b.from.x, &b.to.x, 0) || ray(&b.to.x, &b.from.x, 0)) ? Navigator::There : Navigator::Gone;
            ++rays;
            if (closed != closed_[i]) {
                closed_[i] = closed;
                log_write("Krypt: %s at %.0f %.0f %.0f is %s", b.thing.c_str(), b.centre.x, b.centre.y, b.centre.z, closed ? "there" : "gone");
            }
        }
        if (next_door_ == 0) {
            std::lock_guard lock(g_shared.mutex);
            if (g_shared.closed != closed_) g_shared.closed = closed_, ++g_shared.closed_version;
        }
    }
}

void LiveReader::note_offer(uintptr_t actor, const std::string& name) {
    const uintptr_t component = component_of(actor), asset = component ? read_pointer(component + 0xA8) : 0;
    uint32_t flags = 0, state = 0, price = 0;
    uint8_t kind = 0;
    Spot at, use;
    read(component + 0xD0, flags), read(component + 0x520, state), read(component + 0x490, price), read(asset + 0xB8, kind), read(actor + 0x118, at), read(component + 0x19C, use);
    log_write("Krypt: offered %s (%s) type %u state %u flags %08x koins %u at %.0f %.0f %.0f, use at %.0f %.0f %.0f", name.c_str(), asset ? game_name(asset + 0x80).c_str() : "?", kind, (unsigned)state,
              (unsigned)flags, (unsigned)price, at.x, at.y, at.z, use.x, use.y, use.z);
}

void LiveReader::update(uintptr_t player, bool ray_checked) {
    const uintptr_t manager = read_pointer(game_slide() + build()->krypt);
    uint8_t ready = 0, allowed = 0;
    if (!manager || !read(game_slide() + build()->krypt_ready, ready) || !ready) return;
    const uint32_t now = GetTickCount();
    if (manager != manager_) {  // a new visit
        log_write("Krypt: entered, manager %llx, player %llx", static_cast<unsigned long long>(manager), static_cast<unsigned long long>(player));
        *this = {};
        manager_ = manager;
    }
    const uintptr_t actor = read_pointer(player + 0x20), camera = read_pointer(manager + 0xCE8);
    Live live;
    uint32_t activity = 0;
    int32_t yaw = 0, body_yaw = 0;
    float push = 0;
    if (!actor || !read(actor + 0x118, live.feet) || !read(player + 0x558, activity) || !read(player + 0x324, push) || !read(player + 0x31C, allowed) || !camera || !read(camera + 0x304, yaw)) {
        static int lost = 0;
        if (++lost <= 5) log_write("Krypt: the player could not be read");
        return;
    }
    read(actor + 0x128, body_yaw);
    live.yaw = static_cast<float>(yaw & 0xFFFF) * (2 * 3.14159265f / 65536);
    live.free = activity == 1 && allowed && std::isfinite(live.feet.x) && std::isfinite(live.feet.y) && std::isfinite(live.feet.z);
    live.pushing = push > 0.5f;
    if (const uintptr_t offer = read_pointer(manager + 0x938))
        if (const uintptr_t component = component_of(offer)) live.offered = game_name(component + 0x1D8);
    if (live.offered != offered_) {
        offered_ = live.offered;
        if (!offered_.empty()) note_offer(read_pointer(manager + 0x938), offered_);
    }
    if (now - logged_ > 3000) {
        logged_ = now;
        log_write("Krypt: at %.0f %.0f %.0f, camera %.0f, body %.0f degrees, activity %u, input %u, stick %.2f", live.feet.x, live.feet.y, live.feet.z, live.yaw * 57.2958f, (body_yaw & 0xFFFF) * (360.0f / 65536),
                  (unsigned)activity, allowed, push);
    }
    {
        std::lock_guard lock(g_shared.mutex);
        live.things = g_shared.live.things;
        g_shared.live = live;
        g_shared.seen = now;
        if (map_ != g_shared.map) {
            map_ = g_shared.map;
            doors_.clear();
            next_door_ = 0;
            closed_.assign(map_ ? map_->walk.barriers().size() : 0, Navigator::Unseen);
            for (size_t i = 0; i < closed_.size(); ++i) if (map_->walk.barriers()[i].probe && role_of(map_->walk.barriers()[i].thing) == Role::Door) doors_.push_back(i);
            log_write("Krypt: %u doors and walls to watch, rays %s", static_cast<unsigned>(doors_.size()), ray_checked ? "possible" : "not possible");
        }
    }
    read_things(manager);
    if (ray_checked && map_ && live.free) cast_rays(live.feet);
}

LiveReader g_reader;  // the game's thread only

// ---- the mod's clock --------------------------------------------------------

constexpr uint32_t kGone = 400;  // without an update for this long: paused, in a menu or out of the Krypt
constexpr uint32_t kLeft = 20000;

void play(Noise noise, Spot at, float volume, bool muffled) {
    spatial::Sound sound;
    sound.samples = make_noise(noise);
    sound.at = at;
    sound.volume = volume;
    // The way's own sounds are always near; they should not fade much.
    sound.near_to = muffled ? 250.0f : 600.0f;
    sound.muffled = muffled;
    if (spatial::play(std::move(sound))) audio::wake();
}

// The clock's lock guards everything from here on.
Navigator g_navigator([](const std::wstring& text, bool interrupt) { speech::say(to_utf8(text), interrupt); }, play, later);
bool g_inside = false, g_loading = false, g_failed = false, g_quiet = false, g_free = false;
uint32_t g_closed_version = 0;
std::shared_ptr<const KryptMap> g_loaded;
struct { std::mutex mutex; bool there = false; std::shared_ptr<const KryptMap> map; } g_fresh;  // from the worker

// MK11Access\sounds\chest.wav and so on replace the computed sounds.
void load_recordings() {
    int found = 0;
    for (int i = 0; i < static_cast<int>(Noise::kCount); ++i) {
        const std::string name = std::string(noise_file(static_cast<Noise>(i))) + ".wav";
        std::ifstream in(g_folder / L"sounds" / name, std::ios::binary | std::ios::ate);
        if (!in) continue;
        std::vector<uint8_t> file(std::min<size_t>(static_cast<size_t>(in.tellg()), size_t{16} << 20));
        in.seekg(0);
        in.read(reinterpret_cast<char*>(file.data()), static_cast<std::streamsize>(file.size()));
        std::vector<float> samples = read_wav(file);
        if (samples.empty()) { log_write("Krypt: sound %s cannot be used", name.c_str()); continue; }
        set_recording(static_cast<Noise>(i), std::move(samples));
        ++found;
    }
    log_write("Krypt: %d of %d sounds from files", found, static_cast<int>(Noise::kCount));
}

void load_map() {
    const bool sound = spatial::start(g_folder.wstring());
    if (sound) audio::set_stream(spatial::render);
    const std::filesystem::path file = g_folder / L"krypt.map";
    auto map = std::make_shared<KryptMap>();
    std::vector<float> walls;
    if (ensure_map_file(g_program, file) && load_map_file(g_program, file, *map)) {
        walls.swap(map->walls);  // only the sound needs them
    } else {
        log_write("Krypt: no map");
        map.reset();
    }
    {
        std::lock_guard lock(g_fresh.mutex);
        g_fresh.map = std::move(map);
        g_fresh.there = true;
    }
    // Takes a few seconds: beside the worker, so that the list does not wait. Until then nothing is muffled.
    if (sound) std::thread([walls = std::move(walls)] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        spatial::set_walls(walls);
    }).detach();
}

}  // namespace

void start(const std::wstring& folder) {
    wchar_t program[MAX_PATH];
    GetModuleFileNameW(nullptr, program, MAX_PATH);
    g_program = std::filesystem::path(program).parent_path();
    g_folder = folder;
    std::thread(worker).detach();
    later(load_recordings);
    later([] { ensure_map_file(g_program, g_folder / L"krypt.map"); });
}

void player_updated(uintptr_t player, bool ray_checked) {
    LARGE_INTEGER begin, end, second;
    QueryPerformanceCounter(&begin);
    g_reader.update(player, ray_checked);
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&second);
    // The cost for the game, every half minute.
    static int64_t most = 0, sum = 0, count = 0;
    // And how evenly the pictures come, whoever is to blame. Longer than a second is a menu or a pause.
    static int64_t before = 0, longest = 0, late = 0;
    const int64_t gap = before ? (begin.QuadPart - before) * 1000 / second.QuadPart : 0;
    before = begin.QuadPart;
    if (gap > 40 && gap < 1000) ++late, longest = std::max(longest, gap);
    static uint32_t logged = GetTickCount();
    const int64_t took = (end.QuadPart - begin.QuadPart) * 1'000'000 / second.QuadPart;
    most = std::max(most, took), sum += took, ++count;
    if (const uint32_t now = GetTickCount(); now - logged > 30000) {
        log_write("Krypt: reading takes %lld microseconds a picture, at most %lld; %lld pictures, %lld late, the longest wait %lld ms", static_cast<long long>(sum / count), static_cast<long long>(most),
                  static_cast<long long>(count), static_cast<long long>(late), static_cast<long long>(longest));
        most = sum = count = late = longest = 0;
        logged = now;
    }
}

bool may_navigate() { return g_inside && g_free && !g_quiet; }

void tick(uint32_t now, bool quiet) {
    Live live;
    std::vector<uint8_t> closed;
    bool fresh_doors = false;
    uint32_t seen;
    {
        std::lock_guard lock(g_shared.mutex);
        seen = g_shared.seen;
        if (!seen) return;
        live = g_shared.live;
        if (g_shared.closed_version != g_closed_version) g_closed_version = g_shared.closed_version, closed = g_shared.closed, fresh_doors = true;
    }
    const bool updated = static_cast<int32_t>(now - seen) < static_cast<int32_t>(kGone);
    if (g_inside && static_cast<int32_t>(now - seen) > static_cast<int32_t>(kLeft) && !read_pointer(game_slide() + build()->krypt)) {
        log_write("Krypt: left");
        g_inside = g_free = g_loading = g_failed = false;
        g_navigator.set_map(nullptr);
        g_loaded.reset();
        spatial::stop();
        spatial::set_walls({});
        std::lock_guard lock(g_shared.mutex);
        g_shared.map.reset();
        g_shared.live = {};
        g_shared.seen = 0;
        return;
    }
    if (!g_inside && updated) {
        g_inside = true;
        g_loading = true;
        later(load_map);
    }
    if (g_loading && [] { std::lock_guard lock(g_fresh.mutex); return g_fresh.there ? (g_loaded = std::move(g_fresh.map), g_fresh.there = false, true) : false; }()) {
        g_loading = false;
        g_failed = !g_loaded;
        if (g_loaded) {
            g_navigator.set_map(g_loaded);
            std::lock_guard lock(g_shared.mutex);
            g_shared.map = g_loaded;
        }
    }
    if (fresh_doors) g_navigator.set_barriers(std::move(closed));
    const bool was_free = g_free && !g_quiet;
    g_quiet = quiet;
    if (!updated || quiet) live.free = false;
    g_free = live.free;
    if (was_free && !g_free) spatial::stop();
    if (!updated && !g_navigator.navigating()) return;
    spatial::set_listener({live.feet.x, live.feet.y, live.feet.z + 160}, live.yaw);
    g_navigator.tick(live, now);
}

void list(bool held, uint32_t now) {
    if (held) {
        if (g_failed) return speech::say("The map of the Krypt could not be made. The log says why.", true);
        if (!g_loaded) return speech::say("The map of the Krypt is being made. Wait a moment.", true);
    }
    g_navigator.list(held, now);
}
void move(ListMove move) { g_navigator.move(move); }
void choose(uint32_t now) { if (g_loaded) g_navigator.choose(now); }
void set_options(const Navigator::Options& options) { g_navigator.set_options(options); }

// Through 3D sound if it runs, otherwise plainly from the middle.
void sample(Noise noise, int volume, uint32_t delay_ms) {
    const std::vector<float> one = make_noise(noise);
    std::vector<float> both(2 * size_t{kSampleRate / 1000} * delay_ms);
    for (const float v : one) both.push_back(v * volume / 100), both.push_back(v * volume / 100);
    audio::play(std::move(both));
}

}  // namespace mka::krypt
