// SPDX-License-Identifier: GPL-3.0-only
// The rules for the fight sounds, with made-up positions. Not proof of in-game behaviour.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "fight_cues.h"
#include "settings.h"
#include "tones.h"
using namespace mka;

struct Played { Cue cue; float pan, volume, pitch; };
static std::vector<Played> played;
static std::vector<std::wstring> said;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) std::exit(1);
}
static bool only(Cue cue, int pan) {
    const bool ok = played.size() == 1 && played[0].cue == cue && (pan < 0) == (played[0].pan < 0);
    played.clear();
    return ok;
}

int main() {
    FightCues cues([](Cue c, float pan, float volume, float pitch) { played.push_back({c, pan, volume, pitch}); }, [](const std::wstring& text) { said.push_back(text); });
    FightView view{true, {600, 1400}, {}, 0, 2000};
    uint32_t now = 1000;
    const auto stand = [&](float a, float b, int ticks = 1) { view.x[0] = a; view.x[1] = b; while (ticks--) cues.update(view, now += 15); };
    check(cues.position().empty(), "no position before a fight");
    stand(600, 1400, 20);
    check(played.empty() && cues.position() == L"Opponent right, far", "round start is silent");
    stand(950, 1100); check(cues.position() == L"Opponent right, close", "close");
    stand(1150, 1100, 2); check(played.empty(), "a brush past is not a side switch");
    stand(1150, 1100, 6); check(only(Cue::SideSwitch, -1), "side switch, opponent now left");
    check(cues.position() == L"Opponent left, very close", "position after the switch");
    stand(1150, 1100, 50); check(played.empty(), "side switch once");
    stand(1970, 1800, 5); check(only(Cue::OwnWall, 1), "own back to the right edge");
    check(cues.position() == L"Opponent left, close. Your back is to the wall", "wall in words");
    stand(1850, 1700, 5); stand(1970, 1800, 5); check(played.empty(), "small steps at the edge do not repeat it");
    stand(1500, 1300, 5); stand(1500, 50, 5); check(only(Cue::OtherWall, -1), "opponent at the left edge");
    cues.contact(1, AttackKind::Low, false, now); check(played.empty(), "own hits are silent by default");
    cues.contact(0, AttackKind::Low, false, now); cues.contact(0, AttackKind::Low, false, now + 20); check(only(Cue::Low, 1), "one sound per contact");
    cues.contact(0, AttackKind::Overhead, true, now + 40); check(played.size() == 1 && std::fabs(played[0].volume - 0.3f) < 0.01f, "blocked is quieter"); played.clear();
    cues.contact(-1, AttackKind::Low, false, now + 500); cues.contact(0, AttackKind::Unknown, false, now + 500); check(played.empty(), "unknown is silent");

    FightCues::Options options; options.distance = 50; options.player = 2; cues.set_options(options);
    stand(900, 1000, 100); const size_t near = played.size(); check(played.back().pan < 0, "player 2 hears player 1 on the left"); played.clear();
    for (int i = 0; i < 100; ++i) stand(300 + 3.0f * (i % 2), 1400);
    check(near > 2 * played.size(), "closer is faster"); stand(300, 1400, 400); played.clear();
    stand(300, 1400, 100); check(played.empty(), "no ticking while both stand still");
    // Pause menu: the round stays live and the fighters stand where they were.
    options.say_side = true; cues.set_options(options); played.clear(); said.clear();
    for (int i = 0; i < 40; ++i) stand(300 + 3.0f * (i % 2), 500);
    check(!played.empty(), "ticking before the pause"); played.clear();
    cues.pause(now); for (int i = 0; i < 4; ++i) stand(310 + 3.0f * i, 500); stand(320, 500, 400);
    check(played.empty() && cues.paused(), "silent in the pause menu, from its first moment");
    cues.pause(now); stand(320, 500, 200); check(played.empty() && cues.paused(), "still silent after moving in the menu");
    stand(330, 500, 1); check(!cues.paused(), "the fight goes on"); check(said.empty(), "nothing to say about the same side");
    for (int i = 0; i < 80; ++i) stand(330 + 3.0f * (i % 2), 500);
    check(!played.empty() && played[0].cue == Cue::Distance, "ticking again"); played.clear();
    stand(700, 500, 8); check(played[0].cue == Cue::SideSwitch && said.size() == 1 && said[0] == L"Opponent right", "side in words"); played.clear();
    cues.pause(now); stand(700, 500, 20); cues.contact(1, AttackKind::Low, false, now += 200); check(!cues.paused() && played.size() == 1, "a hit ends the pause too"); played.clear();
    cues.pause(now); for (int i = 0; i < 230; ++i) stand(700 + 3.0f * (i % 2), 500); check(!cues.paused(), "a menu over a fight that never stops"); played.clear();
    // Super move: both fighters stand elsewhere and change sides.
    stand(700, 500, 20); played.clear(); said.clear(); view.scene = true;
    stand(1200, 1200, 50); stand(60, 1990, 50); cues.contact(1, AttackKind::Low, false, now);
    check(played.empty() && said.empty() && cues.position().empty(), "silent in a scene");
    view.scene = false; stand(700, 500, 20); check(!played.empty() && played[0].cue == Cue::Distance && said.empty(), "back after the scene, same side"); played.clear();
    view.scene = true; stand(1200, 1200, 20); view.scene = false; stand(500, 700, 20); check(played[0].cue == Cue::SideSwitch, "a side change in a scene is heard after it"); played.clear();
    view.live = false; stand(1400, 300, 20); cues.contact(1, AttackKind::Low, false, now += 999); check(played.empty() && cues.position().empty(), "silent outside a round");

    const int kinds[] = {0, 0, 1, 2, 3, 2, 2, 1, 1, 5, 5, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4};
    for (int i = 0; i < 25; ++i) check(static_cast<int>(attack_kind(i)) == kinds[i], "attack kind as in the game's own table");
    check(attack_kind(25) == AttackKind::Unknown, "other kinds are unknown");
    for (int cue = 0; cue <= static_cast<int>(Cue::ArenaObject); ++cue) {
        const std::vector<float> tone = make_tone(static_cast<Cue>(cue), -0.8f, 1, 1);
        float left = 0, right = 0;
        for (size_t i = 0; i + 1 < tone.size(); i += 2) { left = std::max(left, std::fabs(tone[i])); right = std::max(right, std::fabs(tone[i + 1])); }
        check(left > 0.1f && left < 1 && left > 2 * right && std::fabs(tone.front()) < 0.01f && std::fabs(tone.back()) < 0.02f, "tone is audible, on its side and free of clicks");
    }
    std::vector<MenuRow> rows = default_settings();
    check(cue_options(rows).distance == 0 && cue_options(rows).wall == 60 && cue_options(rows).only_hits_on_you && speech_options(rows).position, "defaults");
    for (MenuRow& row : rows) {
        check(valid_value(row, row.standard) == row.standard && valid_value(row, -1) == row.standard && valid_value(row, 999) == row.standard, "bad values in the file fall back");
        if (row.key == L"Player") row.value = 2;
        if (row.key == L"HitHeightFor") row.value = 2;
    }
    check(cue_options(rows).player == 2 && speech_options(rows).player == 2 && !cue_options(rows).only_hits_on_you, "chosen values are used");
    int listen = 0;
    for (const MenuRow& row : rows) if (is_listen_row(row)) { ++listen; check(row.choices.size() == 10, "one name per sound"); }
    check(listen == 1 && !cue_options(default_settings()).say_side && !speech_options(default_settings()).health_steps, "one row to listen; more words are off at first");
    std::puts("all passed");
}
