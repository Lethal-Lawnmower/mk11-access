// SPDX-License-Identifier: GPL-3.0-only
// The Krypt: ties the running game, the map, the navigation and the 3D sound together.
#pragma once
#include <cstdint>
#include <string>

#include "kinds.h"
#include "navigator.h"

namespace mka::krypt {

// Makes the map from the installed game if there is none yet, in the background. `folder` is the mod's own.
void start(const std::wstring& folder);
// From the game's own update of the Krypt player, on its thread. `ray_checked`: the ray function is the known one.
void player_updated(uintptr_t player, bool ray_checked);

// The rest belongs to the thread and lock of the mod's clock.
void tick(uint32_t now, bool quiet);          // `quiet`: the settings menu is open, or another program is in front
bool may_navigate();                          // in the Krypt and free to walk
void list(bool held, uint32_t now);
void move(ListMove move);
void choose(uint32_t now);
void set_options(const Navigator::Options& options);
void sample(Noise noise, int volume, uint32_t delay_ms);  // for the settings menu

}  // namespace mka::krypt
