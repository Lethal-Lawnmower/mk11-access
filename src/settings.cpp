// SPDX-License-Identifier: GPL-3.0-only
#include "settings.h"

namespace mka {
namespace {

int value_of(const std::vector<MenuRow>& rows, const wchar_t* key) {
    for (const MenuRow& row : rows)
        if (row.key == key) return row.value;
    return 0;
}

}  // namespace

std::vector<MenuRow> default_settings() {
    const auto toggle = [](const wchar_t* key, const wchar_t* label, const wchar_t* help, int standard = 1) {
        return MenuRow{MenuRow::Toggle, L"Fight", key, label, help, standard, standard, {}};
    };
    const auto volume = [](const wchar_t* key, const wchar_t* label, int standard, const wchar_t* help) {
        return MenuRow{MenuRow::Slider, L"Fight", key, label, help, standard, standard, {}};
    };
    const auto choice = [](const wchar_t* key, const wchar_t* label, std::vector<std::wstring> names, const wchar_t* help) {
        return MenuRow{MenuRow::Choice, key[0] ? L"Fight" : L"", key, label, help, 1, 1, std::move(names), 1};
    };
    return {
        choice(L"Player", L"Your side", {L"Player 1, left", L"Player 2, right"},
               L"Where you start the match. Health, meters and all fight sounds follow it."),
        toggle(L"Position", L"Position on the speech button",
               L"In a fight, Select first says where the opponent is and how far away, then health and meter."),
        volume(L"SideSwitchVolume", L"Side switch sound", 60,
               L"Two rising notes when you and the opponent change sides, on the side where the opponent is now."),
        toggle(L"SideSpoken", L"Say the new side", L"Says Opponent left or Opponent right when you change sides.", 0),
        volume(L"HitHeightVolume", L"Hit height sound", 60,
               L"When an attack lands: high, middle or low pitch for its height. A falling tone is an overhead, three short "
               L"notes a throw, a rough tone cannot be blocked. Quieter when it was blocked."),
        choice(L"HitHeightFor", L"Hit height sound for", {L"Attacks on you", L"All attacks"},
               L"Whether your own attacks also make the hit height sound."),
        volume(L"WallVolume", L"Arena edge sound", 60,
               L"A low thud when your back reaches the edge of the arena, two short notes when the opponent's back does."),
        volume(L"DistanceVolume", L"Distance sound", 0,
               L"A repeated beep on the opponent's side. Faster means closer. Silent when nobody has moved for five seconds."),
        choice(L"", L"Listen to a sound",
               {L"Side switch", L"Your back at the edge", L"Opponent's back at the edge", L"High attack", L"Mid attack", L"Low attack",
                L"Overhead", L"Throw", L"Unblockable", L"Distance"},
               L"Left and right play each fight sound after its name."),
        toggle(L"HealthSteps", L"Health in words", L"Says the health left each time you or the opponent lose a quarter of a bar.", 0),
        toggle(L"Messages", L"Fight messages", L"Finish Him, Fatality, Brutality, First Hit and similar messages."),
        toggle(L"Combos", L"Combo hits and damage", L"The number of hits and the damage when a combo ends."),
        toggle(L"Meter", L"Meters and Fatal Blow", L"When a part of your offensive or defensive meter fills, and when either Fatal Blow is ready."),
    };
}

SpeechOptions speech_options(const std::vector<MenuRow>& rows) {
    SpeechOptions options;
    options.player = value_of(rows, L"Player");
    options.fight_messages = value_of(rows, L"Messages");
    options.combos = value_of(rows, L"Combos");
    options.meter = value_of(rows, L"Meter");
    options.position = value_of(rows, L"Position");
    options.health_steps = value_of(rows, L"HealthSteps");
    return options;
}

FightCues::Options cue_options(const std::vector<MenuRow>& rows) {
    FightCues::Options options;
    options.player = value_of(rows, L"Player");
    options.say_side = value_of(rows, L"SideSpoken");
    options.side_switch = value_of(rows, L"SideSwitchVolume");
    options.hit_height = value_of(rows, L"HitHeightVolume");
    options.only_hits_on_you = value_of(rows, L"HitHeightFor") == 1;
    options.wall = value_of(rows, L"WallVolume");
    options.distance = value_of(rows, L"DistanceVolume");
    return options;
}

int valid_value(const MenuRow& row, int value) {
    const int last = row.kind == MenuRow::Toggle ? 1 : row.kind == MenuRow::Slider ? 100 : row.first + static_cast<int>(row.choices.size()) - 1;
    return value < row.first || value > last ? row.standard : value;
}

bool is_listen_row(const MenuRow& row) { return row.key.empty(); }

}  // namespace mka
