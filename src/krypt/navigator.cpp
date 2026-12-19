// SPDX-License-Identifier: GPL-3.0-only
#include "navigator.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>

namespace mka::krypt {
namespace {

constexpr float kThrough = 1500;          // cost of each blocked place when there is no open way
constexpr float kAhead = 260;             // the beacon runs this far in front
constexpr float kArrived = 90;
constexpr float kEarshot = 1200;
constexpr uint32_t kKeepChoice = 10000;   // reopening the list within this time goes back to the same line
constexpr size_t kMostBumps = 6;

float flat(const Spot& a, const Spot& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Angle from where the camera looks to a spot, in radians, right positive.
float turn_to(const Live& live, const Spot& to) {
    const float a = std::atan2(to.y - live.feet.y, to.x - live.feet.x) - live.yaw;
    return std::remainder(a, 2 * 3.14159265f);
}

std::string plain(const std::wstring& word) { return std::string(word.begin(), word.end()); }  // the mod's own English words

std::wstring metres(float cm) {
    const int m = std::max(1, static_cast<int>(std::lround(cm / 100)));
    return std::to_wstring(m) + (m == 1 ? L" metre" : L" metres");
}

bool has_no_face(std::string_view thing) { return thing.find("Level_Collision") != thing.npos; }

}  // namespace

void Navigator::set_map(std::shared_ptr<const KryptMap> map) {
    leave();
    map_ = std::move(map);
    seen_.assign(map_ ? map_->walk.barriers().size() : 0, Unseen);  // nothing is known of this player's progress yet
    closed_ = seen_;
    lifts_.assign(map_ ? map_->walk.lifts() : 0, WalkMap::LiftAt::Unknown);
    levers_ = lifts_;
    ++barrier_version_;
}

void Navigator::set_barriers(std::vector<uint8_t> seen) {
    if (seen == seen_ || !map_ || seen.size() != map_->walk.barriers().size()) return;
    seen_ = std::move(seen);
    judge_barriers();
}

// Doors are only looked at from near. Those that are objects themselves tell from afar: what can still be opened is closed.
void Navigator::judge_barriers() {
    std::unordered_set<std::string_view> waiting;
    for (const Thing& t : *live_.things) if (t.usable) waiting.insert(t.name);
    std::vector<uint8_t> now = seen_;
    for (size_t i = 0; i < now.size(); ++i) {
        const Barrier& b = map_->walk.barriers()[i];
        if (now[i] == Unseen && waiting.count(b.name)) now[i] = There;
        const Opener* const opener = opener_of(b.name);
        if (!opener || !opener->once || !waiting.count(opener->object)) continue;
        // The ray may not meet the invisible wall in front of the broken bridge, so there the bridge itself decides.
        if (now[i] == Unseen || has_no_face(b.thing)) now[i] = There;
    }
    if (now == closed_) return;
    closed_ = std::move(now);
    ++barrier_version_;
}

void Navigator::leave() {
    held_ = speak_when_ready_ = false;
    listing_.reset();
    entries_.clear();
    for (auto& list : by_category_) list.clear();
    sounds_.clear();
    route_ = {};
    live_ = {};
    layer_ = WalkMap::kNone;
    still_since_ = 0;
}

// Each lift's lever stands on its platform and moves with it. Who has just ridden knows better still.
void Navigator::watch_lifts(const Live& before) {
    using At = WalkMap::LiftAt;
    const WalkMap& walk = map_->walk;
    for (int i = 0; i < walk.lifts(); ++i) {
        const Spot upper = walk.lift_end(i, true), lower = walk.lift_end(i, false);
        At now = lifts_[i];
        if (live_.things != before.things) {
            At lever = At::Unknown;
            float nearest = 600;  // a lift's end in the map is the floor beside the platform
            for (const Thing& t : *live_.things) {
                if (t.kind.word != std::wstring_view(L"Lever") || flat(t.at, upper) > nearest) continue;
                const At at = std::fabs(t.at.z - upper.z) < 120 ? At::Upper : std::fabs(t.at.z - lower.z) < 120 ? At::Lower : At::Unknown;
                if (at != At::Unknown) lever = at, nearest = flat(t.at, upper);
            }
            if (lever != At::Unknown && lever != levers_[i]) now = levers_[i] = lever;
        }
        const bool above = WalkMap::layer_at(live_.feet.z) == WalkMap::Surface;
        if (live_.free && layer_ != WalkMap::kNone && layer_ != WalkMap::layer_at(live_.feet.z) && flat(live_.feet, above ? upper : lower) < 700) now = above ? At::Upper : At::Lower;
        if (now != lifts_[i]) lifts_[i] = now, ++barrier_version_;
    }
    if (live_.free) layer_ = WalkMap::layer_at(live_.feet.z);
}

Navigator::Pass Navigator::pass_now(const std::vector<Spot>& bumps) const {
    const WalkMap& walk = map_->walk;
    Pass pass(walk.size(), WalkMap::Pass::Free);
    for (size_t i = 0; i < walk.barriers().size(); ++i) {
        const Barrier& b = walk.barriers()[i];
        const Role role = role_of(b.thing);
        if (role == Role::Ignored || (role == Role::Door && closed_[i] == Gone)) continue;
        for (const int32_t p : b.places) {
            if (role == Role::Door) pass[p] = std::max(pass[p], closed_[i] == There ? WalkMap::Pass::Blocked : WalkMap::Pass::Unsure);
            else if (pass[p] == WalkMap::Pass::Free) pass[p] = WalkMap::Pass::Costly;
        }
    }
    for (const Spot& bump : bumps)
        for (int dx = -2; dx <= 2; ++dx)
            for (int dy = -2; dy <= 2; ++dy) {
                const int p = walk.nearest({bump.x + dx * WalkMap::kCell, bump.y + dy * WalkMap::kCell, bump.z}, WalkMap::kCell, 60);
                if (p != WalkMap::kNone) pass[p] = WalkMap::Pass::Blocked;
            }
    return pass;
}

// Where the player stands. On a lift's platform, which is not in the map, the floor around it counts.
int Navigator::standing(const WalkMap& walk, const Spot& feet, const WalkMap::Field* among) {
    float reach = 250;
    for (const Lift& l : KryptMap::lifts()) if (flat(feet, l.at) < 450) reach = 550;
    return walk.nearest(feet, reach, 150, among);
}

// The place beside an object from which it can be used. If one can stand much nearer to it than the field reaches, a wall
// is between: then the field does not reach it.
std::vector<int> Navigator::starts_at(const WalkMap& walk, const Entry& target, const WalkMap::Field* among) {
    const bool wide = target.category != Category::Chests && target.category != Category::Breakables && target.category != Category::Bodies;
    const float reach = wide ? 600.0f : 350.0f, up = target.category == Category::Doors || target.category == Category::KeyObjects ? 450.0f : 250.0f;  // tall doors and hanging lamps
    const int nearest = walk.nearest(target.at, reach, up), best = walk.nearest(target.at, reach, up, among);
    if (best == WalkMap::kNone || flat(walk.spot(best), target.at) > flat(walk.spot(nearest), target.at) + 60) return {};
    return {best};
}

// The first closed thing on a way. `from` is where the way through the field begins; towards_start: the player is at the
// start of the field, so the last one counts.
Navigator::Obstacle Navigator::first_obstacle(const KryptMap& map, const std::vector<uint8_t>& closed, const WalkMap::Field& field, const Pass& pass, int from, bool towards_start, WalkMap::Pass what) {
    int hit = WalkMap::kNone;
    for (const int p : map.walk.way(field, from)) {
        if (pass[p] != what) continue;
        hit = p;
        if (!towards_start) break;
    }
    if (hit == WalkMap::kNone) return {};
    for (size_t i = 0; i < map.walk.barriers().size(); ++i) {
        const Barrier& b = map.walk.barriers()[i];
        if (closed[i] == Gone || role_of(b.thing) != Role::Door || !std::binary_search(b.places.begin(), b.places.end(), hit)) continue;
        const Opener* const opener = opener_of(b.name);
        return {obstacle_word(b.thing), opener ? opener->how : L""};
    }
    return {L"Something", {}};
}

// The way as it can really be gone, with closed doors on it: first everything that is open, then what lies behind the doors
// whose gong, lever, chain or tool is within reach, and so on. So no way to a gong leads through the door that it opens.
// Doors that come too late for `until` are Shut in `pass`; the others stay Blocked.
WalkMap::Field Navigator::by_progress(const KryptMap& map, const std::vector<uint8_t>& closed, const Things& things, int here, const std::vector<WalkMap::LiftAt>& lifts, Pass& pass, const Entry* until) {
    const WalkMap& walk = map.walk;
    std::vector<uint8_t> shut(walk.size());  // closed doors over each place
    std::vector<size_t> doors;
    for (size_t i = 0; i < closed.size(); ++i) {
        if (closed[i] != There || role_of(walk.barriers()[i].thing) != Role::Door) continue;
        doors.push_back(i);
        for (const int32_t p : walk.barriers()[i].places) ++shut[p], pass[p] = WalkMap::Pass::Shut;
    }
    WalkMap::Field field = walk.field({here}, pass, kThrough, lifts);
    const auto reached = [&](const Entry& e) { return !starts_at(walk, e, &field).empty(); };
    const auto can_open = [&](const Barrier& b) {
        const Opener* const opener = opener_of(b.name);
        const std::wstring_view tool = tool_source(b.thing);
        bool pointed = false;
        for (const Thing& t : things) {
            const bool opens = opener && *opener->object && t.name == opener->object && (t.usable || !opener->once), gives = !tool.empty() && t.usable && t.kind.word == tool;
            if (!opens && !gives) continue;
            if (!reached({t.name, t.kind.word, Category::KeyObjects, t.at, 0, Reach::None, {}, {}, {}})) return false;
            pointed |= opens;
        }
        return pointed || std::any_of(b.places.begin(), b.places.end(), [&](int32_t p) { return walk.beside(p, field); });
    };
    while (!doors.empty() && !(until && reached(*until))) {
        std::vector<int32_t> opened;
        auto later = std::stable_partition(doors.begin(), doors.end(), [&](size_t i) { return can_open(walk.barriers()[i]); });
        if (later == doors.begin()) later = doors.end();  // nobody knows how: the rest all at once
        for (auto door = doors.begin(); door != later; ++door)
            for (const int32_t p : walk.barriers()[*door].places) if (!--shut[p]) pass[p] = WalkMap::Pass::Blocked, opened.push_back(p);
        doors.erase(doors.begin(), later);
        walk.extend(field, opened, pass, kThrough, lifts);
    }
    return field;
}

// ---- the list ---------------------------------------------------------------

void Navigator::list(bool held, uint32_t now) {
    if (held == held_) return;
    held_ = held;
    if (!held) { closed_list_at_ = now; speak_when_ready_ = false; return; }
    if (!map_) return say_(L"The map of the Krypt is not ready", true);
    if (now - closed_list_at_ > kKeepChoice && !route_.on) selected_.clear();
    if (route_.on) selected_ = route_.target.name, category_ = route_.target.category;
    speak_when_ready_ = true;
    listing_ = std::make_shared<Listing>();
    later_([out = listing_, map = map_, pass = pass_now({}), closed = closed_, lifts = lifts_, things = live_.things, feet = live_.feet] {
        const WalkMap& walk = map->walk;
        std::vector<Entry>& entries = out->entries;
        for (const Thing& t : *things) {
            if (!t.usable || !t.kind.known || WalkMap::layer_at(t.at.z) != WalkMap::layer_at(feet.z)) continue;
            entries.push_back({t.name, t.kind.word, t.kind.category, t.at, 0, Reach::None, {}, {}, {}});
            for (const Lift& l : KryptMap::lifts()) if (entries.back().word == L"Lever" && flat(t.at, l.at) < 60 && std::fabs(t.at.z - l.at.z) < 120) entries.back().word = L"Lift lever";
        }
        for (const Lift& l : KryptMap::lifts()) {
            if (WalkMap::layer_at(l.at.z) != WalkMap::layer_at(feet.z)) continue;  // the other end of it
            entries.push_back({"lift " + plain(l.word), l.word, Category::Lifts, l.at, 0, Reach::None, {}, {}, {}});
            for (int i = 0; i < walk.lifts(); ++i)
                for (const bool upper : {true, false})
                    if (flat(walk.lift_end(i, upper), l.at) < 600 && std::fabs(walk.lift_end(i, upper).z - l.at.z) < 200 && lifts[i] == (upper ? WalkMap::LiftAt::Lower : WalkMap::LiftAt::Upper))
                        entries.back().note = upper ? L"not here, it is down and cannot be called" : L"not here, it is up and cannot be called";
        }
        for (const Mark& m : map->places)
            if (const std::wstring word = place_word(m.name); !word.empty())
                entries.push_back({"place " + m.name + std::to_string(static_cast<int>(m.x)), word, Category::Places, {m.x, m.y, m.z - 128}, 0, Reach::None, {}, {}, {}});
        const int here = standing(walk, feet);
        const auto open = here == WalkMap::kNone ? WalkMap::Field{} : walk.field({here}, pass, WalkMap::Field::kFar, lifts);
        // On foot, without the ride in a lift.
        const auto length = [&](const std::vector<int>& way) {
            float sum = 0;
            for (size_t i = 1; i < way.size(); ++i) if (const float step = walk.distance(way[i - 1], way[i]); step < 300) sum += step;
            return sum;
        };
        WalkMap::Field steps;
        Pass steps_pass;
        for (Entry& e : entries) {
            e.way = flat(e.at, feet);
            if (here == WalkMap::kNone) continue;
            if (const auto at = starts_at(walk, e, &open); !at.empty()) {
                e.reach = Reach::Open;
                e.way = length(walk.way(open, at[0]));
                e.unsure = first_obstacle(*map, closed, open, pass, at[0], true, WalkMap::Pass::Unsure).text();
                continue;
            }
            if (steps.length.empty()) steps_pass = pass, steps = by_progress(*map, closed, *things, here, lifts, steps_pass, nullptr);
            if (const auto at = starts_at(walk, e, &steps); !at.empty()) {
                e.reach = Reach::Behind;
                e.way = length(walk.way(steps, at[0]));
                e.obstacle = first_obstacle(*map, closed, steps, steps_pass, at[0], true).text();
            }
        }
        std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
            if (a.note.empty() != b.note.empty()) return a.note.empty();  // what cannot be used from here comes last
            return a.reach != b.reach ? a.reach < b.reach : a.way < b.way;
        });
        out->done = true;
    });
}

void Navigator::listing_ready() {
    entries_ = std::move(listing_->entries);
    listing_.reset();
    for (auto& list : by_category_) list.clear();
    for (size_t i = 0; i < entries_.size(); ++i) by_category_[static_cast<size_t>(entries_[i].category)].push_back(static_cast<int>(i));
    for (size_t n = 0; shown().empty() && n < by_category_.size(); ++n) category_ = static_cast<Category>((static_cast<size_t>(category_) + 1) % by_category_.size());
    index_ = 0;
    for (size_t i = 0; i < shown().size(); ++i) if (entries_[shown()[i]].name == selected_) index_ = static_cast<int>(i);
    if (speak_when_ready_) say_entry(true);
    speak_when_ready_ = false;
}

void Navigator::move(ListMove move) {
    if (!held_ || listing_ || shown().empty()) return;
    if (move == ListMove::Left || move == ListMove::Right) {
        const int count = static_cast<int>(shown().size());
        index_ = (index_ + (move == ListMove::Right ? 1 : count - 1)) % count;
        return say_entry(false);
    }
    const size_t count = by_category_.size();
    do category_ = static_cast<Category>((static_cast<size_t>(category_) + (move == ListMove::Down ? 1 : count - 1)) % count); while (shown().empty());
    index_ = 0;
    say_entry(true);
}

std::wstring Navigator::direction(const Spot& to) const {
    if (flat(to, live_.feet) < 60) return L"here";
    static constexpr const wchar_t* kWords[] = {L"ahead", L"ahead right", L"right", L"behind right", L"behind", L"behind left", L"left", L"ahead left"};
    const int part = static_cast<int>(std::lround(turn_to(live_, to) / (3.14159265f / 4)));
    std::wstring out = kWords[(part + 8) % 8];
    if (to.z - live_.feet.z > 250) out += L", above";
    if (to.z - live_.feet.z < -250) out += L", below";
    return out;
}

std::wstring Navigator::line(const Entry& e) const {
    std::wstring out = e.word + L", " + metres(e.way) + L", " + direction(e.at);
    if (!e.note.empty()) out += L", " + e.note;
    if (e.reach == Reach::Behind) out += L", way closed: " + e.obstacle;
    if (!e.unsure.empty()) out += L", way may be closed: " + e.unsure;
    if (e.reach == Reach::None) out += L", no way found";
    return out;
}

void Navigator::say_entry(bool with_category) {
    if (shown().empty()) return say_(L"Nothing found", true);
    const Entry& e = entries_[shown()[index_]];
    selected_ = e.name;
    std::wstring out = with_category ? std::wstring(category_name(category_)) + L": " : L"";
    if (route_.on && route_.target.name == e.name) out += L"going there, ";
    say_(out + line(e) + L", " + std::to_wstring(index_ + 1) + L" of " + std::to_wstring(shown().size()), true);
}

void Navigator::choose(uint32_t now) {
    if (!map_ || listing_ || shown().empty()) return;
    const Entry e = entries_[shown()[index_]];
    if (route_.on && route_.target.name == e.name) {
        stop();
        return say_(L"Navigation stopped", true);
    }
    if (!e.note.empty()) return say_(L"Navigation not started. This lift is " + e.note + L" from this side. It has to be ridden from its other end first.", true);
    if (e.reach == Reach::None) return say_(L"No way found to " + e.word, true);
    route_ = {};
    route_.on = true;
    route_.target = e;
    ask_plan(now);
    std::wstring out = L"Navigation started, " + e.word + L", " + metres(e.way);
    if (e.reach == Reach::Behind) out += L", way closed: " + e.obstacle;
    if (!e.unsure.empty()) out += L", way may be closed: " + e.unsure;
    say_(out, true);
}

// ---- the way ----------------------------------------------------------------

void Navigator::ask_plan(uint32_t now) {
    route_.next = std::make_shared<Plan>();
    route_.barriers = barrier_version_;
    route_.asked = now;
    later_([out = route_.next, map = map_, pass = pass_now(route_.bumps), closed = closed_, things = live_.things, lifts = lifts_, target = route_.target, feet = live_.feet]() mutable {
        const WalkMap& walk = map->walk;
        const int here = standing(walk, feet);
        // From the player first: only a place beside the target that can be reached is a good end.
        for (const float through : {WalkMap::Field::kFar, kThrough}) {  // open, or through doors in the order they can be opened
            if (here == WalkMap::kNone) break;
            const auto reached = through == kThrough ? by_progress(*map, closed, *things, here, lifts, pass, &target) : walk.field({here}, pass, through, lifts);
            const auto ends = starts_at(walk, target, &reached);
            if (ends.empty()) continue;
            out->field = walk.field(ends, pass, through, lifts, true);
            out->reach = through == kThrough ? Reach::Behind : Reach::Open;
            if (out->reach == Reach::Behind) out->obstacle = first_obstacle(*map, closed, out->field, pass, here, false).text();
            break;
        }
        out->lost = here == WalkMap::kNone;
        out->pass = std::move(pass);
        out->done = true;
    });
}

void Navigator::follow(uint32_t now) {
    Route& r = route_;
    if (r.next && r.next->done && r.next->lost) r.next.reset();  // on a moving lift, or in the air: ask again later
    if (r.next && r.next->done) {
        if (r.next->reach == Reach::None || (r.next->reach == Reach::Behind && !r.bumps.empty())) {
            if (!r.bumps.empty()) {  // the bumps closed the only way: forget them
                r.bumps.clear();
                ask_plan(now);
                return;
            }
            say_(L"No way found to " + r.target.word + L". Navigation stopped", true);
            return stop();
        }
        if (r.plan && r.plan->reach == Reach::Open && r.next->reach == Reach::Behind) say_(L"Way closed: " + r.next->obstacle, false);  // seen only now
        r.plan = std::move(r.next);
        r.next.reset();
    }
    if (r.barriers != barrier_version_ && !r.next && now - r.asked > 1000) ask_plan(now);
    if (!r.plan && !r.next && now - r.asked > 3000) ask_plan(now);
    if (!r.plan || !live_.free) return;

    const WalkMap& walk = map_->walk;
    const bool offered = !live_.offered.empty() && live_.offered == r.target.name;
    const int place = standing(walk, live_.feet, &r.plan->field);
    if (place == WalkMap::kNone && !offered) {  // off the known ground, or on a moving lift
        if (!r.next && now - r.asked > 3000) ask_plan(now);
        return;
    }
    const std::vector<int> way = offered ? std::vector<int>{} : walk.way(r.plan->field, place);
    if (offered || (way.size() <= 8 && flat(walk.spot(way.back()), live_.feet) < kArrived)) {
        const std::wstring where = direction(r.target.at);
        play_(Noise::Arrived, {r.target.at.x, r.target.at.y, r.target.at.z + 80}, options_.beacon / 100.0f, false);
        say_(L"Arrived, " + r.target.word + (where == L"here" ? L"" : L", " + where), false);
        return stop();
    }
    // As far along the way as one can walk straight, so the sound does not jump from cell to cell.
    int goal = way.front();
    const Lift* lift = nullptr;
    float gone = 0;
    for (size_t i = 1; i < way.size() && gone < kAhead; ++i) {
        const float step = walk.distance(way[i - 1], way[i]);
        if (r.plan->pass[way[i]] == WalkMap::Pass::Blocked && r.plan->reach == Reach::Behind) {
            const Spot where = walk.spot(way[i]);
            if (r.said_obstacle == WalkMap::kNone || flat(walk.spot(r.said_obstacle), where) > 300) {
                const Obstacle o = first_obstacle(*map_, closed_, r.plan->field, r.plan->pass, way[i], false);
                say_(o.word + L" in the way, " + direction(where) + (o.how.empty() ? L"" : L", " + o.how), false);
            }
            r.said_obstacle = way[i];
            break;
        }
        if (step > 300) {  // the two ends of a lift
            if (r.said_lift != way[i]) say_(walk.spot(way[i]).z > live_.feet.z ? L"Lift here, push the lever in its middle to go up" : L"Lift here, push the lever in its middle to go down", false);
            r.said_lift = way[i];
            lift = &*std::min_element(KryptMap::lifts().begin(), KryptMap::lifts().end(), [&](const Lift& a, const Lift& b) {
                const Spot s = walk.spot(way[i - 1]);
                return flat(a.at, s) + std::fabs(a.at.z - s.z) < flat(b.at, s) + std::fabs(b.at.z - s.z);
            });
            break;
        }
        gone += step;
        if (i > 7 && !walk.straight(way.front(), way[i], r.plan->pass)) break;  // not across the corner of a closed door either
        goal = way[i];
    }
    if (now < r.beep_at || !options_.beacon) return;
    Spot at = lift ? Spot{lift->at.x, lift->at.y, live_.feet.z} : walk.spot(goal);  // a lift's platform moves and is not in the map
    at.z += 120;
    play_(Noise::Beacon, at, options_.beacon / 100.0f, false);
    // Always the same sound. It only comes faster: every 0.9 seconds from 30 metres on, every 0.2 at the goal.
    r.beep_at = now + 200 + static_cast<uint32_t>(700 * std::clamp((r.plan->field.at(place) - 150) / 2850, 0.0f, 1.0f));
}

// The stick is pushed and nothing moves: something the map does not know. Goes around it.
void Navigator::watch_stick(uint32_t now) {
    if (!live_.pushing || !live_.free || flat(still_at_, live_.feet) > 35 || !still_since_) {
        still_at_ = live_.feet;
        still_since_ = now ? now : 1;
        return;
    }
    if (now - still_since_ < 1500 || !route_.on || !route_.plan || route_.next) return;
    still_since_ = now;
    const int place = map_->walk.nearest(live_.feet, 250, 150, &route_.plan->field);
    if (place == WalkMap::kNone) return;
    const std::vector<int> way = map_->walk.way(route_.plan->field, place);
    const Spot next = map_->walk.spot(way[std::min<size_t>(way.size() - 1, 5)]);
    // Only if the player walks where the sound is; else it is simply a wall.
    if (std::fabs(turn_to(live_, next)) > 0.8f || route_.bumps.size() >= kMostBumps) return;
    route_.bumps.push_back(next);
    say_(L"Blocked, looking for another way", false);
    ask_plan(now);
}

// ---- the things around ------------------------------------------------------

void Navigator::world(uint32_t now) {
    if (now - world_at_ < 60) return;
    world_at_ = now;
    struct Near { float distance; Noise noise; Spot at; std::string name; int volume; uint32_t every; };
    std::vector<Near> near_things;
    const auto offer = [&](const std::string& name, Noise noise, const Spot& at, int volume, uint32_t every) {
        const float d = flat(at, live_.feet);
        if (volume > 0 && d < kEarshot && std::fabs(at.z - live_.feet.z) < 350) near_things.push_back({d, noise, {at.x, at.y, at.z + 60}, name, volume, every});
    };
    for (const Thing& t : *live_.things) {
        if (!t.usable || !t.kind.known) continue;
        const int volume = t.kind.noise == Noise::Chest ? options_.chests : t.kind.noise == Noise::Spire ? options_.spires : t.kind.noise == Noise::KeyObject ? options_.key_objects
                           : t.kind.noise == Noise::Door ? options_.doors : t.kind.noise == Noise::WeakWall ? options_.walls : t.kind.noise == Noise::Service ? options_.services : options_.breakables;
        offer(t.name, t.kind.noise, t.at, volume, 2200);
    }
    if (map_)
        for (size_t i = 0; i < map_->hazards.size(); ++i) {
            const Mark& m = map_->hazards[i];
            // They hang from above: the danger is at the player's height.
            if (std::fabs(m.z - live_.feet.z) < 2200 && WalkMap::layer_at(m.z) == WalkMap::layer_at(live_.feet.z)) offer("hazard " + std::to_string(i), Noise::Hazard, {m.x, m.y, live_.feet.z + 40}, options_.hazards, 800);
        }
    std::stable_sort(near_things.begin(), near_things.end(), [](const Near& a, const Near& b) { return a.distance < b.distance; });
    if (near_things.size() > 6) near_things.resize(6);
    std::map<std::string, uint32_t> next;
    bool played = false;  // one at a time, so that they do not melt into one
    for (const Near& n : near_things) {
        const auto before = sounds_.find(n.name);
        uint32_t at = before == sounds_.end() ? now : before->second;
        if (!played && static_cast<int32_t>(now - at) >= 0) {
            play_(n.noise, n.at, n.volume / 100.0f, true);
            at = now + n.every;
            played = true;
        }
        next[n.name] = at;
    }
    sounds_ = std::move(next);
}

void Navigator::tick(const Live& live, uint32_t now) {
    const Live before = std::exchange(live_, live);
    if (map_) watch_lifts(before);
    if (map_ && live_.things != before.things) judge_barriers();
    if (listing_ && listing_->done) listing_ready();
    if (map_ && route_.on) {
        follow(now);
        if (route_.on) watch_stick(now);
    }
    if (live_.free && !held_) world(now);
}

}  // namespace mka::krypt
