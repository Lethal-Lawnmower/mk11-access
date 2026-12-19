// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>
#include <vector>

#include "text.h"

// What is known about Mortal Kombat 11's movies. Evidence for every path: docs/screens.md.
namespace mka {

// Texts that are spoken without having focus. Paths are fragments; "#" is a number.
struct TextGroup {
    enum Kind {
        Screen,    // messages and headings; heard after what is being said
        Alert,     // questions and prompts; interrupts
        Cursor,    // the game shows the item under the cursor here; works like focus
        Detail,    // describes the focused item, in the same line before its position; later changes on their own
        Fight      // only with "Fight messages" on
    } kind;
    const char* movie;                // a trailing "*" matches any ending
    std::vector<const char*> fields;  // in speaking order
    int side = 0;                     // 1 left, 2 right: whose half of the screen it is
    bool whole = false;               // one change repeats the other fields
};
const std::vector<TextGroup>& text_groups();
// Like find_fragment, but the fragment ends where a clip name ends.
bool has_fragment(const std::string& path, const char* fragment);

// Clips whose "Selected" means the cursor is there, not that the item was chosen.
bool selected_is_focus(const std::string& movie, const std::string& clip);
// A panel that plays focus labels without being an item, and an item inside an item: the inner one has the cursor.
// The Kombat Kard, the player's own in the main menu and another player's.
inline bool is_kard(const std::string& movie) { return movie == "ui_s_KombatKardModule" || movie == "ui_s_KombatKardPopup"; }
bool is_panel(const std::string& movie, const std::string& clip);
bool is_binding_row(const std::string& movie, const std::string& clip);  // the grid with the buttons, see controls.cpp
bool is_inner_item(const std::string& movie, const std::string& clip);
// Decoration and copies: never spoken.
bool is_ignored(const std::string& movie, const std::string& path);
// What the player types, and chat: neither spoken nor logged.
bool is_typed(const std::string& movie, const std::string& path);
// Names of accounts: spoken where the cursor is, as the game shows them, but never logged.
bool is_account_name(const std::string& movie, const std::string& path);
// Clips that begin invisible, on their "Off" frame. The whole movie is "_root".
bool starts_hidden(const std::string& movie, const std::string& clip);
// A clip that the movie opens by its own script, so labels played by the program do not tell whether it shows.
bool opens_itself(const std::string& movie, const std::string& clip);
// A part that is missing until a label is played on the clip around it.
bool waits_for_parent(const std::string& movie, const std::string& clip);
// What `clip` does not show while it stands on this label (small letters, see paths.h), made from the movies.
bool gone_on_label(const std::string& movie, const std::string& clip, const std::string& label, const std::string& part);
// Titles named once when their screen gets the focus.
bool is_title(const std::string& movie, const std::string& path);
// "Asset/ui_s_MainMenu.gfx" becomes "ui_s_MainMenu".
std::string short_movie_name(const std::string& name);
// The name of a button token such as "vk0D_INT", or the token itself.
std::wstring button_name(const std::wstring& token);

}
