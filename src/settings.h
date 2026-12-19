// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <vector>

#include "fight_cues.h"
#include "settings_menu.h"
#include "speech_options.h"

// Everything the player can change, in one table: the settings file and the
// settings menu both follow it.
namespace mka {

std::vector<MenuRow> default_settings();
SpeechOptions speech_options(const std::vector<MenuRow>& rows);
FightCues::Options cue_options(const std::vector<MenuRow>& rows);
// A value from the file, or the default when it makes no sense.
int valid_value(const MenuRow& row, int value);
// The "Listen to a sound" row is not a setting: choosing in it plays the cue.
bool is_listen_row(const MenuRow& row);

}
