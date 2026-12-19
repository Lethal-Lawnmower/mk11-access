// SPDX-License-Identifier: GPL-3.0-only
// The Krypt's navigation on an invented level: two rooms, a wall with a door, a pillar, and a lift to a cellar.
#include <cmath>
#include <cstdio>
#include <sstream>

#include "krypt/list_pad.h"
#include "krypt/navigator.h"
#include "krypt/noises.h"

using namespace mka::krypt;

static int failed = 0;
static void check(bool ok, const char* what) { if (!ok) { ++failed; std::printf("FAIL %s\n", what); } }

static void box(Body& b, float x0, float y0, float z0, float x1, float y1, float z1) {
    const float c[8][3] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
    const int f[12][3] = {{0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {2, 3, 7}, {2, 7, 6}, {1, 2, 6}, {1, 6, 5}, {3, 0, 4}, {3, 4, 7}};
    for (const auto& t : f) for (const int i : t) b.triangles.insert(b.triangles.end(), c[i], c[i] + 3);
}

struct Scene {
    std::vector<std::wstring> said;
    struct Played { Noise noise; Spot at; uint32_t when; };
    std::vector<Played> played;
    std::shared_ptr<KryptMap> map = std::make_shared<KryptMap>();
    Navigator nav{[this](const std::wstring& text, bool) { said.push_back(text); }, [this](Noise n, Spot s, float, bool) { played.push_back({n, s, now}); }, [](std::function<void()> work) { work(); }};
    Live live;
    uint32_t now = 100000;

    Scene() {
        Body fixed, door;
        box(fixed, 0, 0, -20, 2000, 1000, 0);                              // floor
        for (const auto& [a, b, c, d] : {std::array<float, 4>{-20, 0, 0, 1000}, {2000, 0, 2020, 1000}, {0, -20, 2000, 0}, {0, 1000, 2000, 1020}, {1000, 0, 1020, 400}, {1000, 600, 1020, 1000}, {400, 400, 500, 600}})
            box(fixed, a, b, 0, c, d, 300);
        box(door, 1000, 400, 0, 1020, 600, 300);
        door.name = "Level..Door_1", door.thing = "Krypt_Door_Wood", door.moves = true;
        Body cellar;
        box(cellar, 0, 0, -4020, 1000, 1000, -4000);
        map->walk.add_layer(WalkMap::Surface, {fixed, door});
        map->walk.add_layer(WalkMap::Lair, {cellar});
        map->walk.add_lift({1900, 900, 0}, {900, 900, -4000});
        map->walk.keep_connected(map->walk.nearest({100, 100, 0}, 50, 50));
        nav.set_map(map);
        nav.set_barriers({Navigator::Gone});
        live.free = true;
        live.feet = {100, 100, 0};
        auto things = std::make_shared<std::vector<Thing>>();
        things->push_back({"near", kind_of("Krypt_Chest_01"), {300, 100, 0}, true});
        things->push_back({"used", kind_of("Krypt_Chest_01"), {200, 100, 0}, false});
        things->push_back({"far", kind_of("Krypt_Chest_05"), {1800, 100, 0}, true});
        things->push_back({"lever", kind_of("Krypt_Lever_Pull_01"), {700, 900, 0}, true});
        live.things = things;
        nav.tick(live, now);
    }
    void open_list() { nav.list(true, now); nav.tick(live, now); }
    std::wstring last() const { return said.empty() ? L"" : said.back(); }
    // Walks after the sound. True on arrival.
    bool walk(int steps = 4000) {
        for (int i = 0; i < steps && nav.navigating(); ++i, now += 15) {
            for (size_t n = played.size(); n--;) if (played[n].noise == Noise::Beacon) {
                const float a = std::atan2(played[n].at.y - live.feet.y, played[n].at.x - live.feet.x);
                live.yaw = a;
                const Spot next = {live.feet.x + 4 * std::cos(a), live.feet.y + 4 * std::sin(a), live.feet.z};
                if (map->walk.nearest(next, 16, 40) != WalkMap::kNone) live.feet = next;
                break;
            }
            nav.tick(live, now);
        }
        return !nav.navigating();
    }
};

int main() {
    {
        Scene s;  // the beacon only ever comes faster on the way
        s.open_list();
        s.nav.move(ListMove::Right);
        s.nav.choose(s.now);
        check(s.walk(), "the far chest is reached");
        std::vector<uint32_t> gaps;
        uint32_t before = 0;
        for (const auto& p : s.played) if (p.noise == Noise::Beacon) { if (before) gaps.push_back(p.when - before); before = p.when; }
        check(gaps.size() > 4 && gaps.front() > gaps.back() + 100 && gaps.back() < 350, "faster when closer");
        bool steady = true;
        for (size_t i = 1; i < gaps.size(); ++i) steady &= gaps[i] <= gaps[i - 1] + 30;
        check(steady, "never slower on the way");
    }
    {  // a weak wall has its own sound and volume
        Scene s;
        auto things = std::make_shared<std::vector<Thing>>();
        things->push_back({"wall", kind_of("STI_HammerWall"), {300, 300, 0}, true});
        s.live.things = things;
        s.nav.tick(s.live, s.now += 100);
        check(!s.played.empty() && s.played.back().noise == Noise::WeakWall, "a weak wall sounds");
        check(kind_of("Krypt_Door_Wood").noise == Noise::Door && kind_of("STI_HammerDoor").noise == Noise::WeakWall, "doors that open and doors that break");
        Navigator::Options quiet;
        quiet.walls = 0;
        s.nav.set_options(quiet);
        s.played.clear();
        for (int i = 0; i < 100; ++i) s.nav.tick(s.live, s.now += 100);
        check(s.played.empty(), "its volume can be turned off");
    }
    check(obstacle_word("Krypt_Goro_Door_Left") == L"Goro's door" && obstacle_word("Krypt_STI_CY_GoroDoor1_HKX") == L"Goro's door", "Goro's door has its name");
    {  // a lift can only be taken where its platform is
        Scene s;
        s.map->places.push_back({"Forge", 200, 200, -4000 + 128});
        const auto lever = [&](float z) {
            auto things = std::make_shared<std::vector<Thing>>(*s.live.things);
            std::erase_if(*things, [](const Thing& t) { return t.name == "lift lever"; });
            things->push_back({"lift lever", kind_of("Krypt_Ground_Lever_Push_01"), {1850, 850, z}, true});
            s.live.things = things;
            s.nav.tick(s.live, s.now);
        };
        const auto forge = [&] {
            s.nav.list(false, s.now);
            s.now += 20000;
            s.open_list();
            for (int i = 0; i < 12 && s.last().rfind(L"Places: ", 0) != 0; ++i) s.nav.move(ListMove::Down);
            return s.last();
        };
        lever(-3990);
        check(forge().find(L"no way found") != std::wstring::npos, "platform below: no way down");
        lever(-2000);
        check(forge().find(L"no way found") != std::wstring::npos, "on its way: still the old end");
        lever(10);
        check(forge().find(L"no way found") == std::wstring::npos, "platform above: the way is open");
        s.nav.choose(s.now);
        s.nav.list(false, s.now);
        for (int i = 0; i < 4000 && (s.said.empty() || s.last().rfind(L"Lift here", 0) != 0); ++i) s.walk(1);
        check(s.last().find(L"to go down") != std::wstring::npos, "the lift is announced");
        s.live.feet = {900, 900, -4000};  // ridden; the lever is not read anew
        s.nav.tick(s.live, s.now += 15);
        s.now += 1500;
        check(s.walk() && s.last().rfind(L"Arrived, ", 0) == 0, "on from the lower end");
        s.live.feet = {100, 100, 0};  // put back above by the game, far from the lift: the platform stays below
        s.nav.tick(s.live, s.now += 15);
        check(forge().find(L"no way found") != std::wstring::npos, "the platform stayed below");
    }
    {  // the palace lift, where the game has it, with its platform below
        Scene s;
        Body upper, lower;
        box(upper, 4000, 0, -18, 4700, 500, 2);
        box(lower, 4000, 0, -4038, 4700, 500, -4018);
        auto map = std::make_shared<KryptMap>();
        map->walk.add_layer(WalkMap::Surface, {upper});
        map->walk.add_layer(WalkMap::Lair, {lower});
        map->walk.add_lift({4356, 222, 2}, {4356, 222, -4018});
        s.nav.set_map(map);
        s.live.feet = {4100, 100, 2};
        auto things = std::make_shared<std::vector<Thing>>();
        things->push_back({"lever", kind_of("Krypt_Ground_Lever_Push_01"), {4356, 222, -4012}, true});
        s.live.things = things;
        s.nav.tick(s.live, s.now);
        s.open_list();
        for (int i = 0; i < 12 && s.last().rfind(L"Lifts: ", 0) != 0; ++i) s.nav.move(ListMove::Down);
        while (s.last().find(L"Lift in the palace") == std::wstring::npos) s.nav.move(ListMove::Right);
        check(s.last().find(L"not here, it is down and cannot be called") != std::wstring::npos, "the list says the lift is not here");
        s.nav.choose(s.now);
        check(!s.nav.navigating() && s.last().rfind(L"Navigation not started. This lift is not here", 0) == 0, "no way to a lift that is not here");
        things = std::make_shared<std::vector<Thing>>(*things);
        (*things)[0].at.z = 8;
        s.live.things = things;
        s.nav.list(false, s.now);
        s.nav.tick(s.live, s.now += 20000);
        s.open_list();
        for (int i = 0; i < 12 && s.last().rfind(L"Lifts: ", 0) != 0; ++i) s.nav.move(ListMove::Down);
        check(s.last().find(L"Lift in the palace") != std::wstring::npos && s.last().find(L"not here") == std::wstring::npos, "up: it can be used");
        s.nav.choose(s.now);
        check(s.nav.navigating(), "and navigated to");
    }
    {
        Scene s;
        check(s.map->walk.barriers().size() == 1 && s.map->walk.barriers()[0].probe, "the door is known and can be asked for");
        const Barrier& b = s.map->walk.barriers()[0];
        check((b.from.x - 1010) * (b.to.x - 1010) < 0 || std::fabs(b.from.x - b.to.x) > 30 || std::fabs(b.from.y - b.to.y) > 30, "its ray crosses a face");
        s.open_list();
        check(s.last() == L"Chests: Chest, 2 metres, ahead, 1 of 2", "list opens at the nearest chest; used ones are left out");
        s.nav.move(ListMove::Right);
        check(s.last().rfind(L"Hammer chest, ", 0) == 0 && s.last().ends_with(L"2 of 2"), "right: next in the category");
        check(s.last().find(L"way closed") == std::wstring::npos, "open door: no remark");
        s.nav.move(ListMove::Right);
        check(s.last().ends_with(L"1 of 2"), "around the end");
        s.nav.move(ListMove::Down);
        check(s.last().rfind(L"Levers, chains and key objects: Lever, ", 0) == 0 && s.last().ends_with(L"1 of 1"), "down: next category that has something");
        s.nav.move(ListMove::Up);
        check(s.last().rfind(L"Chests: ", 0) == 0, "up: back");
    }
    {
        Scene s;
        s.open_list();
        s.nav.move(ListMove::Right);
        s.nav.choose(s.now);
        s.nav.list(false, s.now);
        check(s.last().rfind(L"Navigation started, Hammer chest, ", 0) == 0, "start");
        check(s.walk() && s.last().rfind(L"Arrived, Hammer chest", 0) == 0 && std::fabs(s.live.feet.x - 1800) < 120, "walks through the door and arrives");
        check(s.played.back().noise == Noise::Arrived, "sound on arrival");
    }
    {
        Scene s;
        s.nav.set_barriers({1});
        s.open_list();
        s.nav.move(ListMove::Right);
        check(s.last().find(L"way closed: Wooden door") != std::wstring::npos, "closed door is named in the list");
        s.nav.choose(s.now);
        s.nav.list(false, s.now);
        s.walk(1200);
        check(s.nav.navigating() && s.last().rfind(L"Wooden door in the way", 0) == 0 && s.live.feet.x < 1000, "leads to the closed door and says so");
        const size_t before = s.said.size();
        s.walk(400);
        check(s.said.size() == before, "once");
        s.nav.set_barriers({0});
        check(s.walk() && s.last().rfind(L"Arrived", 0) == 0, "goes on when it opens");
    }
    {
        Scene s;
        s.open_list();
        s.nav.choose(s.now);
        s.nav.list(false, s.now);
        s.now += 1000;
        s.open_list();
        check(s.last().rfind(L"Chests: going there, Chest, ", 0) == 0, "the list opens at the goal");
        s.nav.choose(s.now);
        check(!s.nav.navigating() && s.last() == L"Navigation stopped", "the same again stops");
    }
    {  // nobody has looked at the door yet: no claim that the way is open, and none that it is closed
        Scene s;
        s.nav.set_barriers({Navigator::Unseen});
        s.open_list();
        s.nav.move(ListMove::Right);
        check(s.last().find(L"way may be closed: Wooden door") != std::wstring::npos, "a door not looked at yet is said to be unsure");
        s.nav.choose(s.now);
        s.nav.list(false, s.now);
        s.walk(60);
        check(s.nav.navigating(), "the way there starts all the same");
        s.nav.set_barriers({Navigator::There});
        bool told = false;
        s.walk(200);
        for (const auto& t : s.said) told |= t.rfind(L"Way closed: Wooden door", 0) == 0;
        check(told, "told as soon as the door turns out closed");
        s.nav.set_barriers({Navigator::Gone});
        check(s.walk() && s.last().rfind(L"Arrived", 0) == 0, "and on when it is open");
    }
    {  // three rooms in a row and a fourth place behind both: the second gong must not be looked for behind its own door
        Scene s;
        Body fixed, first, second;
        box(fixed, 0, 0, -20, 3000, 1000, 0);
        for (const auto& [a, b, c, d] : {std::array<float, 4>{-20, 0, 0, 1000}, {3000, 0, 3020, 1000}, {0, -20, 3000, 0}, {0, 1000, 3000, 1020}, {1000, 200, 1020, 800}, {1000, 490, 2700, 510}}) box(fixed, a, b, 0, c, d, 300);
        box(first, 1000, 0, 0, 1020, 200, 300);      // into the long lower room, 2000 long
        box(second, 1000, 800, 0, 1020, 1000, 300);  // into the upper one
        first.name = "Krypt_STI_Global_Event..InterpActor_6", first.thing = "Krypt_STI_CY_DoorHalf_HKX", first.moves = true;
        second.name = "Krypt_STI_Global_Event..InterpActor_4", second.thing = "Krypt_STI_CY_DoorHalf_HKX", second.moves = true;
        auto map = std::make_shared<KryptMap>();
        map->walk.add_layer(WalkMap::Surface, {fixed, first, second});
        s.nav.set_map(map);
        auto things = std::make_shared<std::vector<Thing>>();
        things->push_back({"Krypt_STI_Global_Event..MK11KryptStaticActor_11", kind_of("STI_GongVA"), {300, 500, 0}, true});
        things->push_back({"Krypt_STI_Global_Event..MK11KryptStaticActor_12", kind_of("STI_Gong_02"), {1200, 900, 0}, true});
        s.live.things = things;
        s.live.feet = {500, 900, 0};
        s.nav.tick(s.live, s.now);
        s.nav.set_barriers({Navigator::There, Navigator::There});
        s.open_list();
        check(s.last().find(L"First gong, ") != std::wstring::npos && s.last().find(L"closed") == std::wstring::npos, "the first gong is open");
        s.nav.move(ListMove::Right);
        check(s.last().find(L"Second gong, ") != std::wstring::npos && s.last().find(L"way closed: Door, opens with the first gong") != std::wstring::npos, "the second gong is behind the first door, not behind its own");
        s.nav.choose(s.now);
        s.nav.list(false, s.now);
        for (int i = 0; i < 3000 && s.last().find(L"in the way") == std::wstring::npos; ++i) s.walk(1);
        check(s.last().rfind(L"Door in the way, ", 0) == 0 && s.last().find(L", opens with the first gong") != std::wstring::npos && s.live.feet.y < 400, "and the way leads there");
    }
    {  // looking up the neighbours beforehand changes no way
        Body floor, wall, step;
        box(floor, 0, 0, -20, 2000, 2000, 0), box(wall, 900, 0, 0, 920, 1500, 300), box(step, 1300, 900, 0, 1800, 1400, 30);
        WalkMap walk;
        walk.add_layer(WalkMap::Surface, {floor, wall, step});
        const int from = walk.nearest({100, 100, 0}, 50, 50);
        const auto before = walk.field({from}, {}, WalkMap::Field::kFar);
        walk.prepare();
        check(before.length == walk.field({from}, {}, WalkMap::Field::kFar).length, "the same ways after prepare()");
        check(before.at(walk.nearest({1800, 100, 0}, 50, 50)) > 3000, "around the wall");
    }
    {  // a narrow seam in the floor is no gap, a wide one is
        for (const float seam : {10.0f, 40.0f, 100.0f}) {
            Body one, two;
            box(one, 0, 0, -20, 1000, 1000, 0), box(two, 1000 + seam, 0, -20, 2000, 1000, 0);
            WalkMap walk;
            walk.add_layer(WalkMap::Surface, {one, two});
            const auto field = walk.field({walk.nearest({100, 100, 0}, 50, 50)}, {}, WalkMap::Field::kFar);
            check((field.at(walk.nearest({1900, 100, 0}, 50, 50)) != WalkMap::Field::kFar) == (seam < 50), "seams");
        }
    }
    {  // another save: the same door, known from its object although it is far away
        Scene s;
        s.nav.set_barriers({Navigator::Unseen});
        auto things = std::make_shared<std::vector<Thing>>(*s.live.things);
        things->push_back({"Level..Door_1", kind_of("Krypt_Door_Wood"), {1010, 500, 100}, true});
        s.live.things = things;
        s.nav.tick(s.live, s.now);
        s.open_list();
        s.nav.move(ListMove::Right);
        check(s.last().find(L"way closed: Wooden door") != std::wstring::npos, "a door that can still be opened is closed");
    }
    {
        Scene s;  // a lever just behind the wall, with the door closed: near, but not to be reached from this side
        auto things = std::make_shared<std::vector<Thing>>();
        things->push_back({"behind", kind_of("Krypt_Lever_Pull_01"), {1060, 200, 0}, true});
        s.live.things = things;
        s.live.feet = {900, 200, 0};
        s.nav.tick(s.live, s.now);
        s.nav.set_barriers({1});
        s.open_list();
        check(s.last().find(L"Lever, ") != std::wstring::npos && s.last().find(L"way closed: Wooden door") != std::wstring::npos, "a thing behind a wall is not taken for reached");
    }
    {
        Scene s;
        s.open_list();
        s.nav.choose(s.now);
        s.live.offered = "near";
        s.nav.tick(s.live, s.now);
        check(!s.nav.navigating() && s.last().rfind(L"Arrived", 0) == 0, "what the game offers is reached");
    }
    {
        Scene s;  // something the map does not know, in the way of somebody who pushes the stick
        s.open_list();
        s.nav.choose(s.now);
        s.nav.list(false, s.now);
        s.live.pushing = true;
        for (int i = 0; i < 130; ++i) s.nav.tick(s.live, s.now += 15);
        check(s.last() == L"Blocked, looking for another way" && s.nav.navigating(), "stuck: another way");
    }
    {
        Scene s;  // sounds around: the knock of the chest, not of the used one, and nothing while one cannot walk
        for (int i = 0; i < 400; ++i) s.nav.tick(s.live, s.now += 15);
        size_t chest = 0, used = 0;
        for (const auto& p : s.played) chest += p.noise == Noise::Chest && p.at.x == 300, used += p.at.x == 200;
        check(chest >= 2 && chest <= 4 && !used, "chests knock every two seconds");
        s.played.clear();
        s.live.free = false;
        for (int i = 0; i < 400; ++i) s.nav.tick(s.live, s.now += 15);
        check(s.played.empty(), "silent in menus");
    }
    {
        Scene s;  // saved and loaded again
        std::stringstream file;
        check(s.map->save(file), "save");
        KryptMap again;
        check(again.load(file) && again.walk.size() == s.map->walk.size() && again.walk.barriers().size() == 1, "load");
        std::stringstream broken(file.str().substr(0, file.str().size() / 2));
        check(!again.load(broken) && again.walk.empty(), "half a file is no map");
        const auto f = s.map->walk.field({s.map->walk.nearest({100, 100, 0}, 50, 50)}, {}, 0);
        check(f.at(s.map->walk.nearest({500, 500, -4000}, 50, 50)) < WalkMap::Field::kFar, "the lift joins the cellar");
    }
    {
        ListPad p;
        check(!p.filter(ListPad::kUp, ListPad::kUp, true, 1).hidden, "the cross is the game's without the list");
        auto r = p.filter(ListPad::kList, 0, true, 10);
        check(r.opened && r.hidden == ListPad::kList, "holding opens");
        r = p.filter(ListPad::kList | ListPad::kDown, ListPad::kDown, true, 20);
        check(r.moved == ListPad::kDown && r.hidden == (ListPad::kList | ListPad::kDown), "cross moves, hidden");
        check(!p.filter(ListPad::kList | ListPad::kDown, ListPad::kDown, true, 30).moved, "once for each press");
        r = p.filter(ListPad::kDown, ListPad::kDown, true, 40);
        check(r.closed && r.hidden == ListPad::kDown, "letting go closes; the cross stays hidden until let go");
        check(!p.filter(0, 0, true, 50).hidden, "all released");
        check(p.filter(ListPad::kStart, 0, true, 1000).start, "left stick soon after the list starts");
        p.filter(0, 0, true, 1010);
        check(!p.filter(ListPad::kStart, 0, true, 1020).start, "but only once");
        p.filter(0, 0, true, 1030);
        check(!p.filter(ListPad::kList, 0, false, 2000).opened, "not outside the Krypt");
        p.filter(0, 0, true, 2010);
        p.filter(ListPad::kList, 0, true, 2020);
        check(p.filter(ListPad::kList, 0, false, 2030).closed, "a scene closes it");
        p.filter(0, 0, true, 2040);
        check(!p.filter(ListPad::kStart, 0, true, 9000).start, "late: the left stick keeps its other use");
    }
    check(!kind_of("Krypt_Chest_04_Spear").known && kind_of("Krypt_Chest_04").word == L"Spear chest", "the spear in a chest is not a chest");
    check(kind_of("Tresury_CrownOfJerrod").word == L"Crown Of Jerrod", "treasures by their own names");
    check(!kind_of("Krypt_Zombie_02").known && !kind_of("Krypt_Head_SCO").known, "zombies and placed heads are not for the list");
    check(role_of("Krypt_Elevator_Collision") == Role::Ignored && role_of("Krypt_Chest_01") == Role::Furniture && role_of("STI_HammerWall") == Role::Door, "roles");
    check(is_hazard("SwingAxe_01") && is_hazard("Pendulum_01") && !is_hazard("Krypt_Pendulum_Door"), "dangers");
    for (int i = 0; i < static_cast<int>(Noise::kCount); ++i) {
        const auto n = make_noise(static_cast<Noise>(i));
        float most = 0;
        for (const float v : n) most = std::max(most, std::fabs(v));
        check(n.size() > 2000 && most > 0.1f && std::fabs(n.back()) < 0.02f, "noise");
    }
    {
        const auto wav = [](uint16_t kind, uint16_t channels, uint32_t rate, uint16_t bits, const std::string& data) {
            std::string out = "RIFF....WAVEfmt ";
            const auto add = [&](uint32_t v, int bytes) { for (int b = 0; b < bytes; ++b) out += static_cast<char>(v >> (8 * b)); };
            add(16, 4), add(kind, 2), add(channels, 2), add(rate, 4), add(rate * channels * bits / 8, 4), add(channels * bits / 8, 2), add(bits, 2);
            out += "data", add(static_cast<uint32_t>(data.size()), 4);
            out += data;
            return std::vector<uint8_t>(out.begin(), out.end());
        };
        std::string half16, half24;
        for (int i = 0; i < 1000; ++i) half16 += std::string("\x00\x40\x00\x00", 4), half24 += std::string("\x00\x00\xC0", 3);  // left one half, right silent; minus one half
        const auto a = read_wav(wav(1, 2, 44100, 16, half16)), b = read_wav(wav(1, 1, 22050, 24, half24));
        check(a.size() == 1000 && std::fabs(a[500] - 0.25f) < 0.001f, "16 bit stereo becomes one channel");
        check(b.size() == 2000 && std::fabs(b[500] + 0.5f) < 0.001f, "24 bit, another rate");
        check(read_wav(wav(2, 1, 44100, 4, half16)).empty() && read_wav({1, 2, 3}).empty() && read_wav(wav(1, 0, 44100, 16, half16)).empty(), "what cannot be used is refused");
        auto cut = wav(1, 1, 44100, 16, half16);
        cut.resize(cut.size() - 1001);
        check(read_wav(cut).size() == 1499, "a cut file ends early");
        set_recording(Noise::Chest, a);
        check(make_noise(Noise::Chest) == a && make_noise(Noise::Spire) != a, "a recording replaces its sound only");
        set_recording(Noise::Chest, {});
    }
    std::printf("krypt: %s\n", failed ? "failed" : "ok");
    return failed;
}
