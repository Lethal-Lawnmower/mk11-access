// SPDX-License-Identifier: GPL-3.0-only
// The Krypt's navigation: the list while the list button is held, the way to what was chosen, and the sounds of the
// things around. Decides what to say and which sound to make where. No Windows and no game in here.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "kinds.h"
#include "krypt_map.h"

namespace mka::krypt {

// One object of the running game.
struct Thing {
    std::string name;      // the game's fixed name of this object
    Kind kind;
    Spot at;
    bool usable = false;   // visible, not used up
};

// What the game says now.
struct Live {
    bool free = false;      // the player can walk
    Spot feet;
    float yaw = 0;          // the camera's, in radians; growing turns right
    bool pushing = false;   // the stick is pushed
    std::string offered;    // fixed name of the object the game offers to use
    std::shared_ptr<const std::vector<Thing>> things = std::make_shared<std::vector<Thing>>();
};

enum class ListMove { Up, Down, Left, Right };

class Navigator {
public:
    struct Options {
        int beacon = 70;                                                              // volumes in percent
        int chests = 40, spires = 40, key_objects = 50, doors = 30, walls = 40, breakables = 0, services = 40, hazards = 60;
    };
    using Say = std::function<void(const std::wstring&, bool interrupt)>;
    // `muffled`: walls count.
    using Play = std::function<void(Noise, Spot, float volume, bool muffled)>;
    using Later = std::function<void(std::function<void()>)>;                         // runs something slow elsewhere
    Navigator(Say say, Play play, Later later) : say_(std::move(say)), play_(std::move(play)), later_(std::move(later)) {}

    void set_map(std::shared_ptr<const KryptMap> map);
    void set_options(const Options& options) { options_ = options; }
    // Each barrier of the map, in the map's order, as far as the game was asked. Call when something changed.
    enum Barriers : uint8_t { Gone, There, Unseen };
    void set_barriers(std::vector<uint8_t> seen);

    void list(bool held, uint32_t now);
    bool list_open() const { return held_; }
    void move(ListMove move);
    void choose(uint32_t now);                                                        // start, or stop if this is where we are going
    bool navigating() const { return route_.on; }
    void stop() { route_ = {}; }
    void tick(const Live& live, uint32_t now);
    void leave();                                                                     // out of the Krypt

private:
    enum class Reach : uint8_t { Open, Behind, None };
    struct Entry {
        std::string name;
        std::wstring word;
        Category category = Category::Places;
        Spot at;
        float way = 0;                                                                // cm on foot; straight line if not Open
        Reach reach = Reach::None;
        std::wstring obstacle;                                                        // Behind: what is in the way first
        std::wstring unsure;                                                          // Open: a door on the way nobody has looked at yet
        std::wstring note;                                                            // a lift that is at its other end
    };
    struct Obstacle { std::wstring word, how; std::wstring text() const { return how.empty() ? word : word + L", " + how; } };
    struct Listing { std::atomic<bool> done = false; std::vector<Entry> entries; };
    struct Plan { std::atomic<bool> done = false; bool lost = false; WalkMap::Field field; Reach reach = Reach::None; std::vector<WalkMap::Pass> pass; std::wstring obstacle; };
    struct Route {
        bool on = false;
        Entry target;
        std::shared_ptr<Plan> plan, next;
        uint32_t beep_at = 0, asked = 0;
        int barriers = -1;                                                            // version the plan was asked for
        int said_obstacle = WalkMap::kNone, said_lift = WalkMap::kNone;               // places already announced
        std::vector<Spot> bumps;                                                      // where the player got stuck
    };
    using Pass = std::vector<WalkMap::Pass>;

    Pass pass_now(const std::vector<Spot>& bumps) const;
    static std::vector<int> starts_at(const WalkMap& walk, const Entry& target, const WalkMap::Field* among);
    static Obstacle first_obstacle(const KryptMap& map, const std::vector<uint8_t>& closed, const WalkMap::Field& field, const Pass& pass, int from, bool towards_start, WalkMap::Pass what = WalkMap::Pass::Blocked);
    using Things = std::vector<Thing>;
    static WalkMap::Field by_progress(const KryptMap& map, const std::vector<uint8_t>& closed, const Things& things, int here, const std::vector<WalkMap::LiftAt>& lifts, Pass& pass, const Entry* until);
    static int standing(const WalkMap& walk, const Spot& feet, const WalkMap::Field* among = nullptr);
    void judge_barriers();
    void watch_lifts(const Live& before);
    void ask_plan(uint32_t now);
    void listing_ready();
    void say_entry(bool with_category);
    std::wstring line(const Entry& entry) const;
    std::wstring direction(const Spot& to) const;
    const std::vector<int>& shown() const { return by_category_[static_cast<size_t>(category_)]; }
    void follow(uint32_t now);
    void world(uint32_t now);
    void watch_stick(uint32_t now);

    Say say_;
    Play play_;
    Later later_;
    Options options_;
    std::shared_ptr<const KryptMap> map_;
    std::vector<uint8_t> seen_, closed_;                                              // as asked, and with what the objects tell
    std::vector<WalkMap::LiftAt> lifts_, levers_;                                     // where each platform is, and where its lever was last read
    int barrier_version_ = 0;                                                         // also counts changes of the lifts
    Live live_;
    int layer_ = WalkMap::kNone;                                                      // where the player last walked; a ride is not walking

    bool held_ = false, speak_when_ready_ = false;
    uint32_t closed_list_at_ = 0;
    std::shared_ptr<Listing> listing_;
    std::vector<Entry> entries_;
    std::array<std::vector<int>, static_cast<size_t>(Category::kCount)> by_category_;
    Category category_ = Category::Chests;
    std::string selected_;
    int index_ = 0;

    Route route_;
    Spot still_at_;
    uint32_t still_since_ = 0;
    std::map<std::string, uint32_t> sounds_;                                          // when each thing sounds next
    uint32_t world_at_ = 0;
};

}  // namespace mka::krypt
