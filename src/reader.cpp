// SPDX-License-Identifier: GPL-3.0-only
#include "reader.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwctype>

#include "paths.h"
#include "screens.h"

namespace mka {
namespace {

// The game sends several calls for one focus change; wait until they stop, but not for ever.
constexpr uint32_t kSettleMs = 60, kMaxWaitMs = 250;
constexpr uint32_t kMenuPageMs = 120;  // another page of the main menu: its header comes 80 ms after the card
constexpr uint32_t kGroupSettleMs = 200, kGroupMaxWaitMs = 1500;
constexpr uint32_t kComboLostMs = 30000, kHealthSettleMs = 600, kMeterSettleMs = 300;
constexpr const char* kFigure = "StatTextInterface.Cell_";
constexpr const char* kResults = "PlayerWindow.PerformancePanel.Grid.";
constexpr uint32_t kPointsMs = 15000, kRewardsMs = 4000, kRepeatMs = 1500, kHoldMs = 450, kHistoryMs = 1000, kBoxClosedMs = 700;
constexpr uint32_t kCountedMs = 700;      // a figure that counted up has stopped

// The game writes many labels twice, as a copy or alone and with their value.
// The same words twice, one of them longer: only the longer one. "OFF" is not a part of "OFFLINE INPUT DELAY".
void add_part(std::vector<std::wstring>& parts, const std::wstring& text) {
    const auto begins = [](const std::wstring& whole, const std::wstring& start) {
        return whole.compare(0, start.size(), start) == 0 && (whole.size() == start.size() || start.empty() || !std::iswalnum(whole[start.size()]) || !std::iswalnum(start.back()));
    };
    for (std::wstring& part : parts) {
        if (!has_letter(text)) break;  // numbers repeat by chance
        if (!has_letter(part)) continue;
        if (begins(part, text)) return;
        if (begins(text, part)) { part = text; return; }
    }
    parts.push_back(text);
}

// "in 9 seconds" after "in 10 seconds": the same message, counting down.
// Times that the game writes again every second or faster. They are said once with their item; after that only F3 reads them.
bool is_countdown(const std::string& path) {
    const std::string p = small(path);
    for (const char* end : {"timertext.text", "timertextleft.text", "timer.text", "time.text", "timeremaining.text", "timetomatch.text", "timercountdown", "rattimertext.titleprompttext", "krypttimelabel.text"})
        if (ends_with(p, end)) return true;
    return false;
}

bool differs_only_in_numbers(const std::wstring& a, const std::wstring& b) {
    const auto without = [](const std::wstring& text) {
        std::wstring out;
        for (wchar_t c : text) if (c < L'0' || c > L'9') out += c;
        return out;
    };
    return !a.empty() && without(a) == without(b);
}

// Puts "Cell_9" before "Cell_10".
bool natural_less(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (is_digit(a[i]) && is_digit(b[j])) {
            const int x = std::atoi(a.c_str() + i), y = std::atoi(b.c_str() + j);
            if (x != y) return x < y;
            while (i < a.size() && is_digit(a[i])) ++i;
            while (j < b.size() && is_digit(b[j])) ++j;
        } else if (a[i] != b[j]) {
            return a[i] < b[j];
        } else { ++i; ++j; }
    }
    return a.size() - i < b.size() - j;
}

// Fields that only mean something with their heading, which is a text beside them.
struct Pair { const char* value; const char* heading; };
constexpr Pair kPairs[] = {
    {"LineItemValue.text", "LineItemTitle.text"}, {"PointsValue.text", "PointsTitle.text"}, {"BarNumber.text", "AttributeName.text"}, {"AbilityButtonsText.text", "AbilityNameText.text"},
    {"AttackValueText", "AttackTypeText"}, {"DamageRatio.Damage.Text", "DamageRatio.Title.Text"}, {"DifficultyText.text", "DifficultyLabel.text"}, {"HighScoreValue.text", "HighScoreLabel.text"},
    {"RankValue.text", "RankLabel.text"}, {"OpponentsText.text", "OpponentsLabel.text"}, {"CharacterText.text", "CharacterLabel.text"}, {"stats.WinLoss", "stats.WinLossLabel"},
    {"stats.MatchUp", "stats.MatchUpLabel"}, {"numberText", "descText"}, {"scoreText", "headerText"}, {"abilityInputs.Text", "abilityName.Text"}, {"ForgeCostNum.text", "ForgeCostLabel.text"},
    {"PreviewCost.text", "PreviewCostLabel.text"}, {"ModText.text", "ModLabel.text"}};

bool is_digit_wide(wchar_t c) { return c >= L'0' && c <= L'9'; }

// Movies that fill their pages, and set the focus there, while these are still closed.
bool fills_closed_pages(const std::string& movie) { return starts_with(movie, "ui_s_Gear") || is_kard(movie); }

// Where the other half of a pair is: "a.b.Damage.Text" and "a.b.Title.Text" for the pair "b.Damage.Text", "b.Title.Text".
std::string other_half(const std::string& path, const char* own, const char* other) {
    const std::string end = std::string(".") + own;
    return ends_with(path, end) ? path.substr(0, path.size() - end.size() + 1) + other : std::string();
}

// The part of a field that names its line: "modifiers.modifier_#.modName.Text" gives "modifiers.modifier_#".
std::string line_part(const std::string& field) {
    const size_t at = field.rfind('#');
    return at == std::string::npos ? std::string() : field.substr(0, at + 1);
}
// Screens whose item under the cursor has its name somewhere else.
template <typename Texts>
bool text_of_cursor(const std::string& movie, const Texts& texts) {
    for (const TextGroup& group : text_groups()) {
        if (group.kind != TextGroup::Cursor || !movie_matches(group.movie, movie)) continue;
        if (std::string(group.movie) != "*") return true;
        for (const auto& [path, text] : texts) if (has_fragment(path, group.fields[0])) return true;
    }
    return false;
}

// UTF-8, as the arguments of the game's calls are kept.
std::wstring from_bytes(const std::string& bytes) {
    std::wstring out;
    for (size_t i = 0; i < bytes.size();) {
        const unsigned char first = static_cast<unsigned char>(bytes[i++]);
        int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
        uint32_t letter = more == 3 ? first & 7 : more == 2 ? first & 15 : more == 1 ? first & 31 : first;
        for (; more && i < bytes.size(); --more) letter = letter << 6 | (static_cast<unsigned char>(bytes[i++]) & 63);
        if (letter <= 0xFFFF) out += static_cast<wchar_t>(letter);
    }
    return out;
}

std::wstring percent(float part) { return std::to_wstring(static_cast<int>(part * 100 + 0.5f)) + L" percent"; }

}  // namespace

bool is_focus_label(const std::string& label) {
    const std::string l = small(label);
    return starts_with(l, "gainfocus") || l == "snaptogainfocus" || l == "focused" || l == "focus" || l == "infocus" || l == "selectedtofocus" || l == "focusloop";
}
bool is_unfocus_label(const std::string& label) {
    const std::string l = small(label);
    return starts_with(l, "losefocus") || l == "snaptolosefocus" || l == "snaplosefocus" || l == "unfocused" || l == "unfocus" || l == "regular" || is_hidden_label(l);
}

Reader::Movie& Reader::movie(uintptr_t id, const std::string& name) {
    Movie& m = movies_[id];
    if (m.name.empty()) m.name = short_movie_name(name);
    return m;
}

void Reader::movie_opened(uintptr_t id, const std::string& opened) {
    movies_[id] = {};
    Movie& m = movie(id, opened);
    if (pending_.movie == id) pending_ = {};
    if (last_focus_movie_ == id) last_focus_movie_ = 0;
    if (m.name == "ui_i_HUD_SuperMeter") {
        // Player 1's comes first; the second one turns itself to the right.
        int known = 0;
        for (const auto& [other, value] : movies_) known += other != id && value.name == m.name && value.side == 1;
        m.side = known ? 2 : 1;
    } else if (m.name == "ui_i_HUD_Health") {
        fighting_ = false;
        menu_over_since_ = 0;
        offensive_said_ = defensive_said_ = -1;
        quarter_[0] = quarter_[1] = 4;
    } else if (m.name == "ui_i_HUD_General") {
        demo_ = title_;
    } else if (m.name == "ui_ps_CharGrid" || m.name == "ui_ps_CharSelectGrid" || m.name == "ui_ps_ArenaSelect") {
        last_cursor_side_ = 0;
        augments_said_.clear();
    }
}

void Reader::movie_closed(uintptr_t id) {
    if (const auto closed = movies_.find(id); closed != movies_.end() && closed->second.name == "ui_i_HUD_General") demo_ = false;
    if (const auto closed = movies_.find(id); closed != movies_.end() && closed->second.name == "ui_i_HUD_Health") fighting_ = false;
    if (const auto closed = movies_.find(id); closed != movies_.end() && closed->second.name == "ui_s_ListMenu") pause_menu_ = false;
    movies_.erase(id);
    if (pending_.movie == id) pending_ = {};
    if (last_focus_movie_ == id) last_focus_movie_ = 0;
}

// Hidden by SetVisible, by the last label of the clip itself or of one around it,
// or because the clip has not left its "Off" frame yet.
bool Reader::is_shown(const Movie& m, const std::string& path, const std::string& within) const {
    for (std::string clip = path; !clip.empty(); clip = clip == "_root" ? "" : parent(clip).empty() ? "_root" : parent(clip)) {
        if (m.invisible.count(clip)) return false;
        const auto label = m.labels.find(clip);
        if (clip == "ScreenVis" && m.name == "ui_s_GearAugments" && starts_with(path, "ScreenVis.ModalPromptVis.")) continue;  // the prompt on the fighters' page: there while the page with the augments is "Off"
        if (opens_itself(m.name, clip)) ;  // its labels are played by the movie itself, unseen
        else if (label != m.labels.end() ? is_hidden_label(label->second) : clip.size() > within.size() && starts_hidden(m.name, clip)) return false;
        if (clip == within) return true;
        if (clip == "_root") continue;
        const std::string around = parent(clip).empty() ? "_root" : parent(clip);
        const auto outer = m.labels.find(around);
        if (outer != m.labels.end() && gone_on_label(m.name, around, outer->second, leaf(clip))) return false;  // line 12 of a list on "Cells9"
        if (within.empty() && waits_for_parent(m.name, clip) && outer == m.labels.end()) return false;
    }
    return true;
}

std::wstring Reader::panel_text(const Movie& m, const std::string& path) const {
    const auto text = m.texts.find(path);
    return text != m.texts.end() && has_word(text->second.value) && is_shown(m, path) ? text->second.value : std::wstring();
}

std::vector<std::wstring> Reader::texts_under(const Movie& m, const std::string& clip) const {
    std::vector<std::pair<uint32_t, std::wstring>> found;
    const std::string inside = clip + ".";
    bool head_said = false;
    for (auto it = m.texts.lower_bound(inside); it != m.texts.end() && starts_with(it->first, inside); ++it) {
        if (!has_word(it->second.value) || is_title(m.name, it->first) || !is_shown(m, it->first, clip)) continue;
        if (is_inner_item(m.name, it->first) && !is_inner_item(m.name, clip)) continue;  // the keys on a line of the button settings
        if (ends_with(it->first, "levelDiamond.playerLevel.centerText.text")) {  // a bare number; after the name
            if (it->second.value != L"0" && !has_letter(it->second.value)) found.push_back({UINT32_MAX, L"level " + it->second.value});
            continue;
        }
        if (m.name == "ui_s_AIF_SelectOpponent")  // numbers below a heading
            for (const auto& [end, heading] : {std::pair{".Stats.Rank", "RankText"}, std::pair{".Stats.WinLoss", "WinLossText"}})
                if (const std::wstring head = panel_text(m, std::string("BaseGridSelect.Elements.GridSelectInterface.Header.") + heading); ends_with(it->first, end) && !head.empty()) {
                    found.push_back({it->second.order, head + L" " + it->second.value});
                    head_said = true;
                }
        if (head_said) { head_said = false; continue; }
        found.push_back({m.name == "ui_s_KombatFeedModal" && ends_with(it->first, "FocusElement.time.Text") ? UINT32_MAX : it->second.order, it->second.value});  // how long it is sold, after what it is
    }
    std::sort(found.begin(), found.end());
    std::vector<std::wstring> out;
    for (const auto& part : found) add_part(out, part.second);
    return out;
}

// The focus often sits on a frame inside the item, "Cell_3.Cell.highlightP1";
// the item is the nearest clip around it that has texts and a number.
std::string Reader::item_of(const Movie& m, const std::string& clip) const {
    std::string item = clip;
    for (int up = 0; up < 3 && !item.empty(); ++up) {
        if (!texts_under(m, item).empty()) return item;
        if (is_digit(item.back()) && !starts_with(leaf(item), "highlightP")) break;  // never read the neighbours
        item = parent(item);
    }
    return clip;
}

std::vector<std::wstring> Reader::states_of(const Movie& m, const std::string& item) const {
    std::vector<std::wstring> out;
    const std::string inside = item + ".";
    const auto look = [&](const std::string& clip, const std::string& label) {
        if (is_inner_item(m.name, clip) && !is_inner_item(m.name, item)) return;
        if (m.name == "ui_s_GearTabs" && clip.find("AugmentSocketsVis.") != std::string::npos) return;  // a locked socket is not a locked item; gear.cpp says it
        const std::string name = small(leaf(clip));
        const bool on = is_shown_label(label);
        const wchar_t* state = nullptr;
        if (label == "locked" && (name.find("lock") != std::string::npos || name == "focuselement" || name == "imagevis" || name == "portaltype")) state = L"locked";
        else if ((name == "lockedmain" || name == "lock" || name == "locked") && label == "on") state = L"locked";
        else if ((name == "equippedstate" || name == "equipped" || name == "equippedvis") && (label == "on" || label == "equipped" || label == "checked")) state = L"equipped";
        else if (name == "focuselement" && starts_with(label, "equipped")) state = L"equipped";
        else if (name == "purchasedvis" && (label == "on" || label == "unavailable")) state = label == "on" ? L"purchased" : L"unavailable";
        else if (name == "alreadyowned" && label == "on") state = L"owned";
        else if (name == "notenoughresources" && label == "on") state = L"cannot afford";
        else if (name == "checkmarkvis" && (label == "completed" || label == "progress")) state = label == "completed" ? L"complete" : L"started";
        else if (name == "state" && label == "complete") state = L"complete";
        else if (name == "newindicatormain" || name == "newindicatorinterface" || name == "newnotification" || name == "newindicator") {
            const auto own = m.texts.find(clip + ".newMsg.Text");  // the main menu writes the word itself
            if (on && is_shown(m, clip, item) && (own == m.texts.end() || !has_word(own->second.value))) state = L"new";
        }
        else if (name == "allowcheckbox") state = on ? L"checked" : L"not checked";
        else if (name == "charcell" && label == "dead") state = L"defeated";
        else if (name == "afkstate" && label == "on") state = L"away";
        else if (name == "installstatus" && (label == "installing" || label == "inqueue")) state = label == "installing" ? L"installing" : L"waiting to install";
        else if (m.name == "ui_s_ArenaFilter" && name == "cell") state = label == "available" || label == "toggleavailable" ? L"on" : label == "disabled" || label == "toggledisabled" ? L"off" : nullptr;
        else if (name == "detailsvis" && (label == "win" || label == "lose")) state = label == "win" ? L"won" : L"lost";
        else if (name == "icon" || name == "typeicon") state = label == "vs" ? L"Versus" : label == "koth" ? L"King of the Hill" : label == "practice" ? L"Practice" : label == "hotseat" ? L"Hot Seat" : label == "survivor" ? L"Survivor" : nullptr;
        else if (name == "pinggraph" || name == "pingmeter") state = label == "excellent" ? L"excellent connection" : label == "good" ? L"good connection" : label == "med" ? L"medium connection" : label == "bad" ? L"bad connection" : nullptr;
        else if (name == "favstar" && on) state = L"tagged";
        else if ((name == "star" || name == "favoritevis") && on) state = L"favorite";
        if (state && std::find(out.begin(), out.end(), state) == out.end()) out.push_back(state);
        // Pictures that stand for a number.
        if (const auto layout = m.labels.find(parent(clip)); name == "difficulty" && layout != m.labels.end() && starts_with(layout->second, "difficulty") && starts_with(label, "difficulty") && label.size() == 11 && is_digit(label[10]) && is_shown(m, clip, item))  // five places in the movie
            out.push_back(std::wstring(L"difficulty ") + static_cast<wchar_t>(label[10]) + L" of 5");
        if (name == "slotcost" && starts_with(label, "slotcost") && label.size() == 9 && is_digit(label[8]) && is_shown(m, clip, item))
            out.push_back(std::wstring(1, static_cast<wchar_t>(label[8])) + (label[8] == '1' ? L" slot" : L" slots"));
    };
    for (auto it = m.labels.lower_bound(inside); it != m.labels.end() && starts_with(it->first, inside); ++it) look(it->first, it->second);
    return out;
}

std::vector<std::wstring> Reader::companions_of(const Movie& m, const std::string& item, bool before) const {
    std::vector<std::wstring> out;
    int number = -1;
    // The four worlds of the main menu: the picture has the cursor, its name is a clip beside it.
    if (before && m.name == "ui_s_MainMenuWorld" && has_fragment(item, "cardPage.card#") && find_fragment(item, "cardPage.card#", &number) != std::string::npos)
        for (const std::wstring& text : texts_under(m, "cardPage.cardName" + std::to_string(number))) add_part(out, text);
    return out;
}

// Bare numbers mean nothing without the heading of their column. Column 0 is the name; the wide text is the last column
// (places compared in the movie, engine-findings.md).
std::vector<std::wstring> Reader::leaderboard_row(const Movie& m, const std::string& row) const {
    std::vector<std::wstring> out;
    const std::string type = row + ".RowType";
    const auto add = [&](const std::string& path, int column) {
        const auto text = m.texts.find(type + "." + path);
        if (text == m.texts.end() || !has_word(text->second.value) || !is_shown(m, text->first, row)) return;
        const std::wstring heading = column < 0 ? std::wstring() : panel_text(m, "Leaderboard.ColumnGridNav.Column_" + std::to_string(column) + ".Title.Text");
        out.push_back(heading.empty() ? text->second.value : heading + L" " + text->second.value);
    };
    add("RankText.Text", -1);
    const std::string player = type + ".PlayerModule.";
    for (auto it = m.texts.lower_bound(player); it != m.texts.end() && starts_with(it->first, player); ++it)
        if (has_word(it->second.value) && is_shown(m, it->first, row)) add_part(out, (ends_with(it->first, "playerLevel.centerText.text") ? L"level " : L"") + it->second.value);
    for (int i = 0; i < 5; ++i) add("RowText_" + std::to_string(i) + ".Text", i + 1);
    add("WideRowText_0.Text", 6);
    return out;
}

// The player's own line of a leaderboard, without the name. The cursor never comes there.
std::wstring Reader::own_rank(const Movie& m) const {
    std::vector<std::wstring> out;
    if (m.name == "ui_o_Leaderboards") {
        const std::string row = "Leaderboard.RowGridNav.RowSelf", name = row + ".RowType.PlayerModule.gamertag.gamertagText.text";
        if (panel_text(m, row + ".RowType.RankText.Text").empty()) return {};
        const std::wstring account = panel_text(m, name);
        out = leaderboard_row(m, row);
        out.erase(std::remove(out.begin(), out.end(), account), out.end());
        return L"rank " + joined(out);
    }
    for (const auto& [path, text] : m.texts) {  // "RANK 12, SCORE 3400"
        const size_t row = path.find("RATLeaderboard.RowSelf.");
        if (row == std::string::npos) continue;
        for (const auto& [field, heading] : {std::pair{"RankText.Text", "RankHeaderText"}, std::pair{"ScoreText.Text", "ScoreHeaderText"}})
            if (path.compare(row + 23, std::string::npos, field) == 0 && !panel_text(m, path).empty()) out.push_back(panel_text(m, path.substr(0, row + 15) + heading) + L" " + text.value);
    }
    return joined(out);
}

// How each fighter of an AI team did: pictures below them.
std::wstring Reader::team_results(const Movie& m, int side) const {
    std::wstring line;
    for (int i = 0; i < 3; ++i) {
        const auto label = m.labels.find(std::string("EndScreenVis.") + (side == 1 ? "playerTeam" : "opponentTeam") + ".teamDetails.results" + std::to_string(i));
        if (label == m.labels.end()) continue;
        const wchar_t* result = label->second == "winner" ? L" won" : label->second == "loser" ? L" lost" : label->second == "nofight" ? L" did not fight" : nullptr;
        if (result) line += L", fighter " + std::to_wstring(i + 1) + result;
    }
    return line;
}

// The table after a match: what each line is, and the value under each heading.
std::vector<std::wstring> Reader::result_table(const Movie& m, int player) const {
    const std::string grid = "ScreenVis.PlayersVis.Player_" + std::to_string(player) + "." + kResults;
    std::vector<std::wstring> out;
    const std::wstring heads[2] = {panel_text(m, grid + "Header_1.text"), panel_text(m, grid + "Header_2.text")};
    if (const std::wstring title = panel_text(m, grid + "Header_0.text"); !title.empty()) out.push_back(title);
    const auto line = [&](const std::string& title, const std::string& first, const std::string& second) {
        std::wstring text = panel_text(m, grid + title);
        bool any = false;
        for (int column = 0; column < 2; ++column) {
            const std::wstring value = panel_text(m, grid + (column ? second : first));
            if (value.empty()) continue;
            text += (any ? L", " : text.empty() ? L"" : L": ") + (heads[column].empty() ? L"" : heads[column] + L" ") + value;
            any = true;
        }
        if (any) out.push_back(text);
    };
    for (int row = 0; row < 10; ++row) {
        const std::string n = std::to_string(row);
        line("RowTitle_" + n + ".text", "Grid_0_" + n + ".text", "Grid_1_" + n + ".text");
    }
    line("FooterTitle.text", "Footer_0.text", "Footer_1.text");
    return out;
}

// "3 of 7". The game says how many places a list uses ("Lines7", "Cells12");
// otherwise the places that hold a text are counted.
std::wstring Reader::position_of(const Movie& m, const std::string& clip) const {
    if (m.name == "ui_s_GearLoadout" && has_fragment(clip, "cardPanner.cardList.card#")) return {};  // a ring without a first card
    if (const std::wstring place = kard_position(m, clip); !place.empty()) return place;
    std::string place = clip;
    while (!place.empty() && !is_digit(place.back())) place = parent(place);
    if (place.empty()) return {};
    size_t digits = place.size();
    while (digits && is_digit(place[digits - 1])) --digits;
    const std::string list = place.substr(0, digits);
    const std::string kind = small(leaf(list + "x"));  // "lineitemx", "cellx"
    if (starts_with(kind, "highlightp") || starts_with(kind, "focuselement")) return {};
    const int own = std::atoi(place.c_str() + digits);
    const auto numbered = [&](const std::string& path) { return path.size() > digits && is_digit(path[digits]) ? std::atoi(path.c_str() + digits) : -1; };
    if (const auto label = m.labels.find(parent(place)); label != m.labels.end()) {
        for (const char* word : {"lines", "cells"}) {
            const size_t size = std::string(word).size();
            if (!starts_with(label->second, word) || label->second.size() == size || !is_digit(label->second[size])) continue;
            const int count = std::atoi(label->second.c_str() + size);
            return own < count && count > 1 ? std::to_wstring(own + 1) + L" of " + std::to_wstring(count) : std::wstring();
        }
    }
    std::set<int> used;
    const auto heading = [&](int i) { const auto l = m.labels.find(list + std::to_string(i)); return l != m.labels.end() && l->second == "header"; };
    for (auto it = m.texts.lower_bound(list); it != m.texts.end() && starts_with(it->first, list); ++it)
        if (numbered(it->first) >= 0 && has_word(it->second.value) && is_shown(m, it->first, parent(place)) && !heading(numbered(it->first))) used.insert(numbered(it->first));
    for (auto i = used.begin(); i != used.end();)  // the cursor never comes there
        if (*i != own && is_binding_row(m.name, list + std::to_string(*i))) i = used.erase(i); else ++i;
    if (used.empty() && text_of_cursor(m.name, m.texts)) return {};
    for (const char* rows : {"PlayerListGridSelectElement.Cell_#", "RoomListGridSelectElement.Cell_#", "RowGridNav.Row_#"})
        if (has_fragment(clip, rows)) return {};  // nine or ten rows of a longer list
    // Kombat Kard: the cursor stays on the first cell and the list moves under it; how long it is, is not shown.
    if (m.name == "ui_k_KombatKard")
        for (const char* rows : {"BackgroundSelectInterface.Cell_#", "IconSelectInterface.Cell_#", "moduleList.moduleLineItem#"})
            if (has_fragment(clip, rows)) return {};
    std::set<int> closed;
    if (used.empty())  // pictures only: skins, dyes
        for (auto it = m.labels.lower_bound(list); it != m.labels.end() && starts_with(it->first, list); ++it) {
            const size_t end = it->first.find('.', digits);
            if ((end == std::string::npos || it->first.substr(end) == ".menuItem") && is_hidden_label(it->second)) closed.insert(numbered(it->first));
        }
    // Rows in use come first; those that have not been touched yet have no label.
    if (!closed.empty() && *closed.begin() > own) for (int i = 0; i < *closed.begin(); ++i) used.insert(i);
    if (used.empty())
        for (auto it = m.labels.lower_bound(list); it != m.labels.end() && starts_with(it->first, list); ++it)
            if (numbered(it->first) >= 0 && !closed.count(numbered(it->first)) && it->first.find('.', digits) != std::string::npos) used.insert(numbered(it->first));
    if (used.size() < 2 || !used.count(own)) return {};
    const int place_in_list = static_cast<int>(std::distance(used.begin(), used.find(own))) + 1, count = static_cast<int>(used.size());

    // The scroll bar shows which part of the list is on the screen: its length gives the count, its start the first row.
    const bool goals = has_fragment(clip, "dailychallenges.grid.goal#") || has_fragment(clip, "InventoryGrid.Item_#");  // no bar of their own
    const float part = goals ? 0 : m.scroll.second - m.scroll.first;
    if (m.name == "ui_i_movelist" && has_fragment(place, "MoveListBaseLayer.Elements.GridSelectInterface.Cell_#") && part > 0 && part < 100) {
        const auto bar = m.labels.find("MoveListBaseLayer.Elements.bar");
        if (bar != m.labels.end() && is_shown_label(bar->second)) {  // headings count as rows there
            const int whole = static_cast<int>((*used.rbegin() + 1) * 100 / part + 0.5f);
            return std::to_wstring(own + 1 + static_cast<int>(m.scroll.first * whole / 100 + 0.5f)) + L" of " + std::to_wstring(whole);
        }
    }
    if (m.name == "ui_s_GearTabs") {  // the bar belongs to the list of pieces, not to the slots; one row down moves it by one row (log of 2026-12-19)
        const auto bar = m.labels.find(parent(place) + ".Scrollbar");
        if (bar == m.labels.end() || bar->second != "on" || part <= 0 || part >= 100) return std::to_wstring(place_in_list) + L" of " + std::to_wstring(count);
        const int whole = static_cast<int>((*used.rbegin() + 1) * 100 / part + 0.5f);
        return std::to_wstring(own + 1 + static_cast<int>(m.scroll.first * whole / 100 + 0.5f)) + L" of " + std::to_wstring(whole);
    }
    if (m.name != "ui_i_movelist" && part > 0 && part < 100) return {};  // how the rows of the other long lists scroll is not known
    return std::to_wstring(place_in_list) + L" of " + std::to_wstring(count);
}

void Reader::focus_changed(uintptr_t id, Movie& m, const std::string& clip, bool gained, uint32_t now) {
    if (is_panel(m.name, clip)) return;
    const bool inner = is_inner_item(m.name, clip);
    const auto inside = [](const std::string& a, const std::string& b) { return a == b || starts_with(a, b + "."); };
    if (!gained) {
        m.focus.erase(std::remove(m.focus.begin(), m.focus.end(), clip), m.focus.end());
        if (pending_.movie == id && !pending_.value) {
            pending_.clips.erase(std::remove(pending_.clips.begin(), pending_.clips.end(), clip), pending_.clips.end());
            if (pending_.clips.empty()) pending_ = {};
        }
        return;
    }
    // Frames inside a focused item play the same label; the item counts once.
    for (const std::string& known : m.focus)
        if (known != clip && inside(clip, known) && !inner) return;
    m.focus.erase(std::remove_if(m.focus.begin(), m.focus.end(), [&](const std::string& known) { return inside(known, clip) && (known == clip || !is_inner_item(m.name, known)); }), m.focus.end());
    m.focus.push_back(clip);
    if (fills_closed_pages(m.name) && !is_shown(m, clip)) return;  // said when the page opens, see gear_opened
    if (!pending_.active || pending_.movie != id || pending_.value) pending_ = {true, false, id, now, now, {}, {}};
    auto& clips = pending_.clips;
    clips.erase(std::remove_if(clips.begin(), clips.end(), [&](const std::string& known) { return inside(known, clip); }), clips.end());
    clips.push_back(clip);
    pending_.last = now;
}

void Reader::text_set(uintptr_t id, const std::string& name, const std::string& raw_path, const std::wstring& raw, uint32_t now) {
    Movie& m = movie(id, name);
    const std::string path = canonical(raw_path);
    if (is_ignored(m.name, path)) return;
    document_text(m, path, raw, now);
    // The Krypt writes the player's place in the world here many times a second. It is kept, never spoken, and holds nothing up.
    if (is_coordinates(path)) { Text& place = m.texts[path]; place = {clean_text(raw), place.order ? place.order : ++order_}; return; }
    if (m.name == "ui_s_ListMenu" && path == "pressStart.message.text") title_ = true;
    Text& text = m.texts[path];
    // "@[Down][Away]" in some fighters' move highlights: the sign is not part of the move.
    const std::wstring value = clean_text(raw.compare(0, 2, L"@[") == 0 ? raw.substr(1) : raw);
    if (starts_with(m.name, "ui_i_HUD_")) fight_text(m, path, value, now);  // also when nothing changed: two combos can be equal
    practice_hit(m, path, value, now);  // the same: ten cells in a ring, a cell can get the same level again
    if (text.order && text.value == value) return;
    const bool existed = text.order != 0;
    text = {value, existed ? text.order : ++order_};
    learn_wallet(m, path);
    if (existed && m.name == "ui_s_MainMenuWorld") m.refilled = now;
    // The cards are a ring and not every step lights another one; the inventory can scroll under the cursor.
    if (const bool ring = m.name == "ui_s_GearLoadout" && path == "lodaoutPanel.loadoutName"; existed && (ring || ends_with(path, "InventoryPreview.PreviewItemName.text")) && !pending_.active)
        for (const std::string& clip : m.focus)
            if (has_fragment(clip, ring ? "cardPanner.cardList.card#" : "InventoryGrid.Item_#") && is_shown(m, clip)) pending_ = {true, false, id, now, now, {clip}, {}};
    if (existed && is_kard(m.name) && ends_with(path, "ActiveAkkolade.TitleText") && !pending_.active)  // the medallions scroll under the cursor
        for (const std::string& clip : m.focus)
            if (starts_with(clip, parent(parent(path)) + ".Akkolade_") && is_shown(m, clip)) pending_ = {true, false, id, now, now, {clip}, {}};
    lesson_text(m, path, value, now);
    practice_text(m, path, now);
    mark_groups(m, path, false, now);
    if (is_kard(m.name) && path.find(".ActiveStatsVis.") != std::string::npos) {  // up and down go to the next fighter: the whole page is new
        if (existed && ends_with(path, "StatsBox.Attacking.text")) { mark_groups(m, parent(parent(path)), true, now); m.list_opened = now; }
        return;
    }
    if (existed && binding_text(id, m, path, now)) return;
    if (existed && is_countdown(path)) return;  // neither a new value of the item nor a reason to wait longer with it
    if (pending_.active && pending_.movie == id) { pending_.last = now; return; }
    // A value changing inside the focused item: left or right on an option.
    if (m.name == "ui_s_GearLoadout" && has_fragment(path, "cardPanner.cardList.card#")) return;  // the ring moved; the name below tells
    const bool move_row = (m.name == "ui_i_movelist" && has_fragment(path, "MoveListBaseLayer.Elements.GridSelectInterface.Cell_#")) ||
                          (is_kard(m.name) && is_inner_item(m.name, path));  // rows are filled again while scrolling
    if ((!existed && !move_row) || pending_.active || last_focus_movie_ != id) return;
    for (const std::string& clip : m.focus)
        if (starts_with(path, item_of(m, clip) + ".") && (!is_inner_item(m.name, path) || is_inner_item(m.name, clip))) {
            // Another player scrolled into the row: all of it is new, not one value.
            if (has_fragment(path, "gamertagText.text") || leaf(path) == "playerName" || move_row) pending_ = {true, false, id, now, now, {clip}, {}};
            else if (ends_with(path, "AudioToggleInterface.option.Audio.AudioText.Text")) pending_ = {true, true, id, now, now, {}, path.substr(0, path.size() - 20) + "ToggleElement.Value.ValueText"};
            else pending_ = {true, true, id, now, now, {}, path};
            return;
        }
}

void Reader::label_played(uintptr_t id, const std::string& name, const std::string& raw_clip, const std::string& raw_label, uint32_t now) {
    Movie& m = movie(id, name);
    const std::string clip = canonical(raw_clip), label = small(raw_label);
    if (is_ignored(m.name, clip + ".")) return;
    std::string& known = m.labels[clip];
    const bool changed = known != label, returned = known == "buildoff", opened_again = known == "off";
    known = label;
    if (changed && leaf(clip) == "icon") learn_wallet(m, clip);
    lesson_label(m, clip, label, changed, now);
    document_label(m, clip, label, changed, now);
    practice_label(m, clip, label, now);
    // The cursor's labels replace these on the same clip, so they are kept apart.
    if (label == "locked") m.labels[clip + ".locked"] = label;
    else if (label == "base" || label == "unlocked" || label == "show" || leaf(clip) == "EquippedState") m.labels.erase(clip + ".locked");
    if (changed && m.name == "ui_s_ListMenu" && clip == "screenFade") pause_menu(label == "buildon", now);
    if (m.name == "ui_i_movelist") {
        if (changed && clip == "MoveListBaseLayer" && label == "buildon") move_heading_.clear();
        if (changed && clip == "MoveListBaseLayer" && (label == "buildoff" || label == "off")) moves_closed(now);
        if (changed && !pending_.active && last_focus_movie_ == id && has_fragment(clip, "GridSelectInterface.Cell_#.FocusElement") && leaf(clip) == "FocusElement" &&
            std::find(m.focus.begin(), m.focus.end(), parent(clip)) != m.focus.end()) pending_ = {true, false, id, now, now, {parent(clip)}, {}};
    }
    if (changed && (m.name == "ui_c_MsgBox" || m.name == "ui_s_BetaMsgBox") && clip == "msgBoxAnim") {  // a box without an answer leads somewhere else
        box_closed_ = 0;
        for (const char* option : {"optionLeft", "optionCenter", "optionRight"})
            if (const auto text = m.texts.find(std::string("msgBoxAnim.backing.buttons.navigationGroup.") + option); label == "buildoff" && text != m.texts.end() && has_word(text->second.value)) box_closed_ = now ? now : 1;
    }
    if (starts_with(m.name, "ui_i_HUD_")) return fight_label(m, clip, label, now);
    // Who fights in a tower, the player or the game: the switch is called "Off" and "On", and both show their word.
    if (changed && m.name == "ui_ps_CharGrid" && leaf(clip) == "AutoFighterCallout" && (label == "on" || label == "off"))
        if (const auto visible = m.labels.find(parent(clip)); visible != m.labels.end() && visible->second == "visible" && is_shown(m, parent(clip))) {
            const auto value = [&](const char* field) { const auto text = m.texts.find(clip + field); return text == m.texts.end() ? std::wstring() : text->second.value; };
            if (const std::wstring state = value(label == "on" ? ".OnText.text" : ".OffText.text"), what = value(".autoFighterText"); has_word(state)) say(has_word(what) ? what + L", " + state : state, true);
        }
    // "Not enough slots": written once, then played again at every try, without a label that takes it away.
    if (small(leaf(clip)) == "warning" && label == "trigger") mark_groups(m, clip, true, now);
    if (changed && m.name == "ui_kr_HUD" && clip == "baseScreen.DeathScreenVis" && label == "buildon") say(L"You died", true);  // a picture, no text
    if (changed && m.name == "ui_kr_Map" && clip == "MapVis" && label == "buildon" && !pause_menu_) say(L"Map", true);  // the same; the pause menu shows it behind itself
    const bool story_wait = m.name == "ui_s_ChapterTitles" && clip == "loadingText";  // shown again for each skipped scene; no label takes it away
    if ((changed || story_wait) && is_shown_label(label)) mark_groups(m, clip, true, now);

    if (changed && m.name == "ui_s_TowersMain" && leaf(clip) == "RewardsState" && label == "toexpanded") { mark_groups(m, clip, true, now); m.list_opened = now; }
    if (changed && m.name == "ui_s_TowersMain" && leaf(clip) == "DifficultySelect" && (label == "tobrutal" || label == "tonormal"))  // both words stay on the screen
        if (const std::wstring chosen = panel_text(m, clip + (label == "tobrutal" ? ".BrutalText.text" : ".NormalText.text")); !chosen.empty()) say(chosen, true);
    // A box closed over the fighters: the cursor is on the fighter again, so say and repeat that one.
    if (changed && m.name == "ui_ps_CharGrid" && label == "buildoff" && (leaf(clip) == "optionBox" || leaf(clip) == "loadouts") && parent(clip).find("module") != std::string::npos)
        mark_groups(m, parent(clip) + ".charNameState", true, now);

    if (changed) gear_opened(id, m, clip, label, now);
    if (changed && m.name == "ui_s_GearAIFighter" && clip == "ScreenVis" && is_hidden_label(label)) m.title.clear();
    if (changed && m.name == "ui_s_AIF_BattleLog" && leaf(clip) == "ScreenTextVis")  // two pages; their headings change color only
        if (const std::wstring page = panel_text(m, clip + (label == "attackingscreen" ? ".AttackingTextVis.Header.Text" : ".DefendingTextVis.Header.Text")); !page.empty()) say(page, true);
    // Back in the main menu from a page that lay over it: the cursor never left its card, so no label tells of it.
    if (opened_again && m.name == "ui_s_MainMenuModules" && clip == "DescTextVis" && label == "on" && !pending_.active)
        for (auto& [world, other] : movies_)
            if (other.name == "ui_s_MainMenuWorld" && last_focus_movie_ != world && !other.focus.empty()) {
                other.title.clear();
                pending_ = {true, false, world, now, now, other.focus, {}};
                break;
            }
    if (changed && is_kard(m.name) && clip == "_root" && label == "buildon") mark_groups(m, "module.customizePrompt", true, now);
    if (changed && is_kard(m.name) && leaf(clip) == "ActiveStatsVis" && label == "buildon") m.list_opened = now;
    // The medallions: the cursor was set there long before the page was entered.
    if (changed && is_kard(m.name) && leaf(clip) == "ActiveAkkolade" && label == "active" && !pending_.active)
        for (const std::string& focus : m.focus)
            if (starts_with(focus, parent(clip) + ".Akkolade_") && is_shown(m, focus)) pending_ = {true, false, id, now, now, {focus}, {}};

    // Back from the variations to the fighters: the same button comes back with them.
    if (changed && returned && m.name == "ui_ps_CharGrid" && leaf(clip) == "settingsIcon" && label == "buildon") mark_groups(m, parent(clip) + ".charNameState", true, now);

    const bool selected = selected_is_focus(m.name, clip);
    if (selected && label != "normal") {  // "TopToSelected", "SelectedTop"; "SelectedToTop", "Top"
        const bool gained = is_focus_label(raw_label) || ends_with(label, "toselected") || (starts_with(label, "selected") && !starts_with(label, "selectedto")) || label == "selectedtop";
        return focus_changed(id, m, clip, gained, now);
    }
    // The list of pieces was closed: the cursor is on its slot again.
    if (m.name == "ui_s_GearTabs" && label == "unselected" && has_fragment(clip, "TabsContainer.Tab_#.Tab.Slot_#") && ends_with(parent(clip), ".Tab")) return focus_changed(id, m, clip, true, now);
    if (is_focus_label(raw_label)) return focus_changed(id, m, clip, true, now);
    if (is_unfocus_label(raw_label)) return focus_changed(id, m, clip, false, now);
    // The graphics page plays some labels again in every frame; waiting for those would delay each line.
    if (changed && pending_.active && pending_.movie == id) pending_.last = now;
}

void Reader::function_called(uintptr_t id, const std::string& name, const std::string& path, const std::string& argument, uint32_t now) {
    const std::string method = leaf(path), clip = parent(path);
    if (method == "gotoAndPlay" || method == "gotoAndStop" || method == "SetHighlightState") return label_played(id, name, clip, argument, now);
    Movie& m = movie(id, name);
    if (method == "TweenScrollBar" || method == "SnapScrollBar") {
        float from = 0, to = 0;
        const size_t digits = argument.find_first_of("0123456789");
        const bool read = digits != std::string::npos && std::sscanf(argument.c_str() + digits, "%f , %f", &from, &to) == 2;
        if (read && is_kard(m.name)) m.bars[canonical(clip)] = {from, to};
        if (read && (!is_kard(m.name) || (is_shown(m, canonical(path)) && path.find(".detailsPanel.") == std::string::npos))) m.scroll = {from, to};  // the Kard also sets the bars of its closed pages; kard_position has the others
        return;
    }
    if (document_scrolled(m, method, now)) return;
    if (method == "setText") {  // store and notifications
        // The store gives its text twice in one call, "%ls,%ls": before and after scrolling.
        const size_t half = argument.size() / 2;
        const bool twice = argument.size() % 2 && argument[half] == ',' && argument.compare(0, half, argument, half + 1, half) == 0;
        std::wstring text = from_bytes(twice ? argument.substr(0, half) : argument);
        // What a bundle has, one thing on each line. A line that ends in a letter or number is not the end of a sentence.
        for (size_t at = 1; at + 1 < text.size(); ++at)
            if (text[at] == L'\n' && std::iswalnum(text[at - 1]) && text.find_first_not_of(L" \r\n", at) != std::wstring::npos) text.replace(at, 1, L", ");
        text_set(id, name, clip + ".Text", text, now);
    }
}

void Reader::visible_set(uintptr_t id, const std::string& name, const std::string& raw_clip, bool visible) {
    Movie& m = movie(id, name);
    if (visible) m.invisible.erase(canonical(raw_clip)); else m.invisible.insert(canonical(raw_clip));
}

// Notes that a group has something new. A clip that appears brings all its fields.
// What a button opens whose text is only the button.
std::wstring Reader::opened_by(const Movie& m, const std::string& path) const {
    if (ends_with(path, "PerformanceRewards.LeaderboardPromptVis.Prompt.Text")) return L"leaderboard";
    if (ends_with(path, "ExpandVariationCallout.buttonText")) return L"variation details";
    const std::string icon = "settingsIcon.callout.Text";
    if (!ends_with(path, "." + icon)) return {};
    const auto box = m.texts.find(path.substr(0, path.size() - icon.size()) + "optionBox.panelHeader.headerText.Text");  // what the box will be called
    return box != m.texts.end() && has_word(box->second.value) ? box->second.value : std::wstring();
}

void Reader::mark_groups(Movie& m, const std::string& path, bool whole_clip, uint32_t now) {
    // The story prepares its "please wait" long before it is shown.
    if (!whole_clip && m.name == "ui_s_ChapterTitles" && starts_with(path, "loadingText.")) return;
    // Paths are kept without "_root.". The Kombat Kard says its parts itself, one by one, as they appear.
    const std::string inside = path == "_root" && !is_kard(m.name) ? "" : path + ".";
    const auto& groups = text_groups();
    for (size_t i = 0; i < groups.size(); ++i) {
        if (!movie_matches(groups[i].movie, m.name)) continue;
        bool marked = false;
        for (const char* fragment : groups[i].fields) {
            bool hit = !whole_clip && has_fragment(path, fragment);
            if (whole_clip)
                for (auto it = m.texts.lower_bound(inside); it != m.texts.end() && starts_with(it->first, inside); ++it)
                    if (has_fragment(it->first, fragment)) { m.spoken.erase(it->first); hit = true; }
            if (!hit || marked) continue;
            marked = true;
            Due& due = m.due[i];
            if (!due.since) due.since = now;
            due.last = now;
            // A clip that comes back needs all its fields again, not only the first one. Tried on every log of Injustice 2:
            // nothing else changed there than "+10 CREDITS" becoming "+10 CREDITS, COMBO".
            if (!whole_clip) break;
        }
    }
}

// "PERFORMANCE REWARDS: 1,229 Koins, 15 Soul Fragments". The currencies are pictures; their clips are named after them.
std::wstring Reader::rewards(const Movie& m, int player) const {
    const std::string wallet = "ScreenVis.PlayersVis.Player_" + std::to_string(player) + ".PlayerWindow.WalletVis.Wallet.";
    std::wstring line;
    for (const auto& [clip, name] : {std::pair{"Koins", L" Koins"}, std::pair{"Souls", L" Soul Fragments"}, std::pair{"Chunks", L" Hearts"}}) {
        std::wstring amount = panel_text(m, wallet + clip + ".Delta.plusText");
        if (!amount.empty() && amount[0] == L'+') amount.erase(0, 1);
        if (!amount.empty() && amount != L"0") line += (line.empty() ? L"" : L", ") + amount + name;
    }
    const std::wstring title = panel_text(m, wallet + "RewardTitle.Text");
    return line.empty() || title.empty() ? line : title + L": " + line;
}

void Reader::tick_groups(uintptr_t id, Movie& m, uint32_t now) {
    const auto& groups = text_groups();
    for (auto it = m.due.begin(); it != m.due.end();) {
        const TextGroup& group = groups[it->first];
        const bool cursor = group.kind == TextGroup::Cursor, is_box = m.name == "ui_c_MsgBox" || m.name == "ui_s_BetaMsgBox";
        if (collect_) {
            if (group.kind != TextGroup::Detail) { ++it; continue; }
            if (collect_side_ && group.side && group.side != collect_side_) { ++it; continue; }
        } else if (m.name == "ui_s_EventResults" && std::find(group.fields.begin(), group.fields.end(), std::string("PointsValue.text")) != group.fields.end() && !m.spoken.empty() &&
                   now - it->second.last < kGroupSettleMs && now - it->second.since < kPointsMs) { ++it; continue;  // the total is still counting up
        } else if (now - it->second.last < (cursor ? kSettleMs : kGroupSettleMs) && now - it->second.since < (cursor ? kMaxWaitMs : kGroupMaxWaitMs)) { ++it; continue; }
        // A description waits for its item.
        if (!collect_ && group.kind == TextGroup::Detail && pending_.active) { ++it; continue; }
        if (!collect_ && group.kind == TextGroup::Screen && pending_.active && pending_.movie == id && !pending_.value) { ++it; continue; }  // the item would cut it off
        // Online both players choose at once. The other one's cursor waits until it rests.
        if (group.kind == TextGroup::Cursor && online_ && group.side && group.side - 1 != me() && now - it->second.last < kCountedMs) { ++it; continue; }
        it = m.due.erase(it);

        if (m.name == "ui_i_EndOfMatch" && std::string(group.fields[0]).find("Wallet.RewardTitle") != std::string::npos) {
            for (int player : {me(), 1 - me()}) {
                const std::wstring line = rewards(m, player);
                std::wstring& said = m.spoken["rewards" + std::to_string(player)];
                if (line == said) continue;
                said = line;
                if (line.empty()) continue;
                say((player == me() ? L"" : L"Opponent: ") + line, false);
                rewards_said_ = now ? now : 1;
            }
            continue;
        }
        if (m.name == "ui_i_EndOfMatch" && std::string(group.fields[0]).find("Grid.Header_#") != std::string::npos) {
            for (int player : {me(), 1 - me()}) {
                const std::wstring table = joined(result_table(m, player));
                std::wstring& said = m.spoken["results" + std::to_string(player)];
                if (table == said || table.empty()) continue;
                said = table;
                say((player == me() ? L"You: " : L"Opponent: ") + table, false);
            }
            continue;
        }

        if (std::string(group.fields[0]).find("RowSelf.") != std::string::npos) {  // the player's own place, below the others
            const std::wstring line = own_rank(m);
            std::wstring& said = m.spoken["own rank"];
            if (!line.empty() && line != said) say(L"You: " + line, false);
            said = line;
            continue;
        }

        std::vector<std::wstring> all, fresh;
        std::string state_said;  // one line can have several fields
        // Profile figures: scrolling moves every figure up a line; only what was not there before is news.
        std::set<std::wstring> figures;
        for (const auto& [path, said] : m.spoken) if (path.find(kFigure) != std::string::npos) figures.insert(said);
        for (size_t first = 0; first < group.fields.size();) {
            // Fields of the same numbered line are read line by line, not column by column.
            const std::string line = line_part(group.fields[first]);
            size_t last = first + 1;
            while (!line.empty() && last < group.fields.size() && line_part(group.fields[last]) == line) ++last;
            std::vector<std::pair<size_t, const std::string*>> paths;
            for (size_t f = first; f < last; ++f)
                for (const auto& [path, text] : m.texts) if (has_fragment(path, group.fields[f])) paths.push_back({f, &path});
            const auto line_of = [&line](const std::string& path) { return line.empty() ? std::string() : path.substr(0, find_fragment(path, line.c_str())); };
            std::stable_sort(paths.begin(), paths.end(), [&](const auto& a, const auto& b) {
                const std::string x = line_of(*a.second), y = line_of(*b.second);
                return line.empty() || x == y ? a.first < b.first : natural_less(x, y);
            });
            first = last;
            for (const auto& [field, found] : paths) {
                const std::string& path = *found;
                const Text& text = m.texts.at(path);
                // A fighter never played: the page says so, and its sixteen figures are all zero.
                if (const size_t figure = std::min(path.find(".StatsBox.Attacking_"), path.find(".StatsBox.Defending_")); figure != std::string::npos) {
                    const auto played = m.labels.find(path.substr(0, figure) + (path[figure + 10] == 'A' ? ".StatsBox.DamageRatioAttacking" : ".StatsBox.DamageRatioDefending"));
                    if (played != m.labels.end() && played->second == "damageoff") continue;
                }
                if (const size_t helper = path.find(".StatsBox.HelperText"); helper != std::string::npos)
                    if (const auto played = m.labels.find(path.substr(0, helper) + ".StatsBox.DamageRatio" + path.substr(helper + 20)); played != m.labels.end() && played->second == "damageoff") continue;
                if (!has_word(text.value) || !is_shown(m, path)) { m.spoken.erase(path); continue; }
                // An ability that takes two or three slots is written into each of them.
                if (const size_t slot = path.find(".ability"); m.name == "ui_i_PauseLoadout" && slot != std::string::npos && path[slot + 8] > '0' && path[slot + 8] <= '9') {
                    std::string name = path.substr(0, slot + 9) + ".abilityName.Text", before = name;
                    --before[slot + 8];
                    if (const std::wstring ability = panel_text(m, name); !ability.empty() && ability == panel_text(m, before)) { m.spoken[path] = text.value; continue; }
                }
                if (history_edge_.movie == id && now - history_edge_.since < kHistoryMs && path.find("CharacterHistory_") != std::string::npos &&
                    !ends_with(line_of(path), "_" + std::to_string(history_edge_.row))) { m.spoken[path] = text.value; continue; }
                if (path.find(kFigure) != std::string::npos) {
                    if (!ends_with(path, "value.ValueText")) continue;
                    const auto head = m.texts.find(parent(parent(path)) + ".title.TitleText");
                    const std::wstring figure = (head != m.texts.end() ? head->second.value + L": " : std::wstring()) + text.value;
                    m.spoken[path] = figure;
                    all.push_back(figure);
                    if (!figures.count(figure)) fresh.push_back(figure);
                    continue;
                }
                if (path == button_line(m)) {
                    if (const std::wstring hint = button_hints(m); !hint.empty()) fresh.push_back(hint);
                    continue;
                }
                // "WINS" and "4": said together, and the heading alone only when it has no value.
                bool paired = false, heading_only = false;
                for (const Pair& pair : kPairs) {
                    if (const std::string value = other_half(path, pair.heading, pair.value); !value.empty() && !panel_text(m, value).empty()) { heading_only = true; break; }
                    const std::string heading = other_half(path, pair.value, pair.heading);
                    const std::wstring head = heading.empty() ? std::wstring() : panel_text(m, heading);
                    if (head.empty()) continue;
                    const std::wstring line_text = head + (head.back() == L':' ? L" " : L": ") + text.value;
                    all.push_back(line_text);
                    if (m.spoken[path] != line_text) fresh.push_back(line_text);
                    m.spoken[path] = line_text;
                    paired = true;
                    break;
                }
                if (paired || heading_only) continue;
                if (m.name == "ui_s_StoryQTE" && ends_with(path, "PlayerName.Text")) {
                    if (m.spoken[path] != text.value) fresh.push_back((ends_with(path, "leftPlayerName.Text") ? L"Left: " : L"Right: ") + text.value);
                    m.spoken[path] = text.value;
                    continue;
                }
                if (ends_with(path, "ing.DamageRatio.Text") && path.find(".StatsBox.DamageRatio") != std::string::npos) {  // a number below a flame
                    if (m.spoken[path] != text.value) fresh.push_back(L"damage ratio " + text.value);
                    m.spoken[path] = text.value;
                    continue;
                }
                if (ends_with(path, "VictoryVis.endUI.wins.titleText.text")) {  // "WINS" is drawn below the name
                    if (m.spoken[path] != text.value) fresh.push_back(text.value + L" WINS");
                    m.spoken[path] = text.value;
                    continue;
                }
                if (ends_with(path, "SpecialConditionWarningMain.SpecialConditionWarningText.text") && !collect_ && now - item_spoken_ < kRepeatMs &&
                    std::any_of(history_.begin(), history_.end(), [&](const std::wstring& line) { return line.find(text.value) != std::wstring::npos; })) { m.spoken[path] = text.value; continue; }  // it blinks
                if (ends_with(path, "GalleryCountMain.GalleryCountText.text")) {  // a locked picture has no title
                    const auto lock = m.labels.find(parent(parent(parent(path))) + ".LockedIconMain");
                    const std::wstring line_text = text.value + (lock != m.labels.end() && lock->second == "locked" ? L", locked" : L"");
                    if (m.spoken[path] != line_text) fresh.push_back(line_text);
                    m.spoken[path] = line_text;
                    continue;
                }
                if (ends_with(path, "AIFighterManagement.ManagementUsedText.text")) {  // "45" and "/60" are two texts
                    const std::wstring line_text = text.value + panel_text(m, path + "2") + L" points used";
                    if (m.spoken[path] != line_text) fresh.push_back(line_text);
                    m.spoken[path] = line_text;
                    continue;
                }
                // The movie's own script gives a price of the premium shop the picture "Premium", and the program never changes it.
                if (m.name == "ui_s_KombatFeedModal" && path.find(".row.Price.") != std::string::npos && !has_letter(text.value)) {
                    if (m.spoken[path] != text.value) fresh.push_back((ends_with(path, "DiscountText.text") ? L"before: " : L"") + text.value + L" Time Krystals");
                    m.spoken[path] = text.value;
                    continue;
                }
                if (ends_with(path, "AugmentSellVis.AugmentSell.amountText")) {  // how many, changed with up and down
                    if (m.spoken[path] != text.value) fresh.push_back(L"Amount " + text.value);
                    m.spoken[path] = text.value;
                    continue;
                }
                // A button alone, beside a picture of what it opens.
                if (const std::wstring opens = opened_by(m, path); !opens.empty()) {
                    if (m.spoken[path] != text.value) fresh.push_back(text.value + L": " + opens);
                    m.spoken[path] = text.value;
                    continue;
                }
                // "Yes" and its button, which is a text of its own.
                const bool button = ends_with(path, "Button");
                const auto add = [&](std::vector<std::wstring>& parts) {
                    if (button && !parts.empty()) parts.back() += L": " + text.value;
                    else if (!parts.empty() && text.value.size() > 1 && text.value[0] == L'/' && is_digit_wide(text.value[1])) parts.back() += text.value;  // "0" and "/5"
                    else add_part(parts, text.value);
                };
                add(all);
                std::wstring& before = m.spoken[path];
                if (before == text.value && (!cursor || path.find("titleBox") != std::string::npos)) continue;
                if (!cursor && now - item_spoken_ < kRepeatMs && std::find(item_parts_.begin(), item_parts_.end(), text.value) != item_parts_.end()) { before = text.value; continue; }  // the item said so already
                if (is_box && !typing_ && differs_only_in_numbers(before, text.value)) { before = text.value; continue; }
                if (is_countdown(path) && !before.empty() && fresh.empty()) { before = text.value; continue; }
                before = text.value;
                add(fresh);
                if (button) continue;
                // "Complete" is the frame of the line or of its parent.
                for (std::string clip = parent(path), end = line_of(path); clip.size() >= end.size() && !line.empty() && state_said != end; clip = parent(clip)) {
                    const auto label = m.labels.find(clip);
                    if (label == m.labels.end()) continue;
                    const std::string& l = label->second;
                    const bool done = l == "complete" || l == "completed" || l == "completedbuildon" || l == "prevcompleted" || l == "alreadycompleted" || l == "specialcompleted";
                    if (!done && l != "incomplete" && l != "notcompleted" && l != "specialnotcompleted") continue;
                    const wchar_t* state = done ? L"complete" : L"not complete";
                    for (auto* parts : {&all, &fresh}) if (!parts->empty()) parts->back() += std::wstring(L", ") + state;
                    state_said = end;
                    break;
                }
            }
        }
        if (m.name == "ui_i_UniversalUnlock" && fresh.size() > 1)  // "10,000 CREDITS" under the heading "CREDITS"
            fresh.erase(std::remove_if(fresh.begin(), fresh.end(), [&](const std::wstring& part) {
                return std::any_of(fresh.begin(), fresh.end(), [&](const std::wstring& other) { return other.size() > part.size() && other.compare(other.size() - part.size(), part.size(), part) == 0; });
            }), fresh.end());
        if (fresh.empty()) continue;
        if (m.name == "ui_kr_World") {
            const auto shown = [&](const std::string& prompt) { const auto l = m.labels.find(prompt); return l != m.labels.end() && is_shown_label(l->second); };
            if (shown("Prompt_1") && !shown("Prompt_0")) fresh.insert(fresh.begin(), L"Spear");  // this prompt has only a button
            // When the player cannot pay, the game takes the action away and leaves the price.
            if (const auto hold = m.labels.find("Prompt_0.ButtonHoldMeter"); shown("Prompt_0") && hold != m.labels.end() && hold->second == "locked" &&
                std::none_of(fresh.begin(), fresh.end(), [](const std::wstring& part) { return part == L"Locked" || part == L"LOCKED"; }))  // the game's own word
                fresh.push_back(panel_text(m, "Prompt_0.BasicPopupMsgMain.msgText.Text").empty() && !panel_text(m, "Prompt_0.currencyText.Text").empty() ? L"not enough" : L"locked");
        }
        // What is left once the item's own words are gone, a bare "1", says nothing.
        if (group.kind == TextGroup::Detail && now - item_spoken_ < kRepeatMs && std::none_of(fresh.begin(), fresh.end(), has_letter)) continue;
        if (group.kind == TextGroup::Fight && (demo_ || !options_.fight_messages)) continue;
        if (m.name == "ui_s_GearLoadout" && group.kind == TextGroup::Screen && !m.hints.insert(joined(fresh)).second) continue;  // the help beside "create", once a visit
        // While a name is typed the box writes it again with every key; the rest of the box has been said.
        const bool echo = typing_ && is_box && m.spoken.count("typing");
        if (is_box) { if (typing_) m.spoken["typing"] = L"1"; else m.spoken.erase("typing"); }
        std::wstring line = joined(group.whole && !echo ? all : fresh);
        if (cursor) {
            for (const std::string& clip : m.focus)
                for (const std::wstring& state : states_of(m, clip)) line += L", " + state;
            const bool variation = std::string(group.fields[0]).find(".LoadoutSelectButton.") != std::string::npos;
            if (variation) {  // the ring keeps one card in the middle, and that one has the cursor
                const std::string module = "playerSelectPos.playerSelectGrid.P" + std::to_string(group.side) + "module.loadouts.";
                if (const auto star = m.labels.find(module + "loadoutSelect.cardVis.cardPanner.cardList.card6.defaultStar"); star != m.labels.end() && star->second == "on") line += L", default";
                const std::string path = module + "loadoutFrame.frameVis.titleText";  // "CHOOSE VARIATION", once each time
                if (const std::wstring title = panel_text(m, path); !title.empty() && m.spoken[path] != title) { m.spoken[path] = title; line = title + L", " + line; }
            }
            if (starts_with(m.name, "ui_ps_Char") && !variation)
                for (const std::wstring& state : fighter_states(m, group.side)) line += L", " + state;
            // Alone, the player chooses for both fighters, and for that moment the game gives them the other side.
            if (side_known_ && group.side - 1 == me() && !m.first_side) m.first_side = group.side;
            const bool for_opponent = side_known_ && !online_ && starts_with(m.name, "ui_ps_Char") && group.side && m.first_side && m.first_side != group.side;
            const bool alone = side_known_ && m.name == "ui_ps_ArenaSelect" && group.side && panel_text(m, "grid.p" + std::to_string(3 - group.side) + "ArenaName.arenaName.Text").empty();
            const bool own_fighter = m.name == "ui_ps_CharSelectGrid" && group.side == 1 && panel_text(m, "playerInfo.p2Info.info.nameText").empty();  // Kustomize has one cursor
            if (group.side && group.side != last_cursor_side_ && !alone && !own_fighter)
                line = (for_opponent ? L"Opponent" : !side_known_ ? L"Player " + std::to_wstring(group.side) : group.side - 1 == me() ? L"You" : L"Opponent") + L", " + line;
            if (group.side) last_cursor_side_ = group.side;
            last_focus_movie_ = id;
            item_spoken_ = now;
            item_parts_.clear();
            if (!group.side || group.side - 1 == me())
                if (const std::wstring hint = button_hints(m); !hint.empty()) line += L", " + hint;
            if (m.name == "ui_s_TowersMain") {  // which towers these are, once
                const std::string path = "ScreenVis.Screen.MainTitle.titleText";
                if (const std::wstring title = panel_text(m, path); !title.empty() && m.spoken[path] != title) { m.spoken[path] = title; line = title + L", " + line; }
            }
            std::vector<std::wstring> details;  // one line of speech with the item
            collect_side_ = group.side;
            add_details(id, m, details, 0, now);
            collect_side_ = 0;
            if (own_fighter)
                if (const std::wstring owned = fighter_summary(panel_text(m, "playerInfo.p1Info.info.nameText")); !owned.empty()) details.push_back(owned);
            for (const std::wstring& detail : details) line += (line.back() == L'.' ? L" " : L", ") + detail;
            it = m.due.begin();  // some of them are gone now
        }
        const bool other = group.side && group.side - 1 != me();
        if (other && (group.kind == TextGroup::Fight || (m.name == "ui_i_KombatLeagueResults" && group.kind == TextGroup::Screen))) line = L"Opponent: " + line;
        if ((m.name == "ui_i_PauseLoadout" || m.name == "ui_c_LoadScreen" || m.name == "ui_s_AIF_EndMatch") && group.side) line = (group.side - 1 == me() ? L"You: " : L"Opponent: ") + line;
        if (m.name == "ui_s_AIF_EndMatch" && group.side) line += team_results(m, group.side);
        if (m.name == "ui_o_Connecting" && group.kind == TextGroup::Alert)
            for (const char* player : {"1", "2"})
                if (const auto link = m.labels.find(std::string("looking.foundPopup.connectionDetails.P") + player + "ConnectionType"); link != m.labels.end() && (link->second == "wifi" || link->second == "lan"))
                    line += std::wstring(L", player ") + static_cast<wchar_t>(player[0]) + (link->second == "wifi" ? L" Wi-Fi" : L" LAN");
        // Opened with a button: the player wants this now, not after the description (user, 2026-12-19, for the objectives of Injustice 2).
        const bool asked = group.kind == TextGroup::Screen && m.list_opened && now - m.list_opened < 3000;
        if (asked) m.list_opened = 0;
        if (!cursor && !collect_ && line == last_group_ && now - last_group_time_ < 100) continue;
        if (!collect_) { last_group_ = line; last_group_time_ = now; }
        say(line, (cursor && !(online_ && other)) || group.kind == TextGroup::Alert || asked);
    }
}

// Facts of the item under the cursor that the game does not write again when the next item has the same.
void Reader::mark_fact(Movie& m, const std::string& clip, uint32_t now) {
    if (m.name == "ui_s_TutorialHUBDetails" && is_shown(m, clip + ".text")) mark_groups(m, clip, true, now);
}

// Item, description and position are one line of speech: the description goes in at `place`, before the position.
// What the game writes later than that still follows as a line of its own.
void Reader::add_details(uintptr_t id, Movie& m, std::vector<std::wstring>& parts, size_t place, uint32_t now) {
    std::vector<std::wstring> details;
    collect_ = &details;
    tick_groups(id, m, now);
    collect_ = nullptr;
    parts.insert(parts.begin() + static_cast<std::ptrdiff_t>(place), details.begin(), details.end());
}

// "KUSTOMIZE" above its cards. The first page has no header.
std::wstring Reader::menu_header() const {
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_s_MainMenuModules") continue;
        const auto bar = m.labels.find("tabVis");
        if (bar == m.labels.end() || !is_shown_label(bar->second)) continue;
        for (int i = 0; i < 4; ++i) {
            const std::string header = "tabVis.headerBar.header" + std::to_string(i);
            if (const auto label = m.labels.find(header); label != m.labels.end() && is_focus_label(label->second)) return field(m, (header + ".focusElement.Text").c_str());
        }
    }
    return {};
}

// "TOURNAMENT, 2 of 8": the tab above a page of the options. The same page again after leaving the options is a new visit.
std::wstring Reader::options_page(const Movie& page) const {
    if (page.name != "ui_s_Options" && page.name != "ui_s_QlocOptions" && page.name != "ui_s_QlocControllerConfig" && page.name != "ui_s_ControllerConfig" && page.name != "ui_s_Brightness" && page.name != "ui_s_OptionsModule") return {};
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_s_OptionsModule" || !is_shown(m, "optionsVis.options.tabs")) continue;
        for (const auto& [clip, label] : m.labels)
            if (has_fragment(clip, "options.tabs.Title_#") && leaf(clip).compare(0, 6, "Title_") == 0 && is_focus_label(label))
                if (const std::wstring name = panel_text(m, clip + ".FocusElement.text"), place = position_of(m, clip); !name.empty()) return place.empty() ? name : name + L", " + place;
    }
    return {};
}

void Reader::announce(Movie& m, uint32_t now, bool interrupt) {
    title_ = false;
    std::vector<std::wstring> parts;
    if (pending_.value) {
        if (const auto text = m.texts.find(pending_.path); text != m.texts.end() && has_word(text->second.value)) {
            std::wstring line = text->second.value;
            // An audio preset and what it is meant for.
            const size_t toggle = pending_.path.find("AudioToggleInterface.");
            if ((m.name == "ui_s_Options" || m.name == "ui_s_QlocOptions") && toggle != std::string::npos)
                if (const auto about = m.texts.find(pending_.path.substr(0, toggle) + "AudioToggleInterface.option.Audio.AudioText.Text"); about != m.texts.end() && about != text && has_word(about->second.value))
                    line += L", " + about->second.value;
            if (is_preset(m, pending_.path) && ends_with(pending_.path, ".PrimaryText.Text")) {  // another preset: what can be done with it, and its buttons
                const std::wstring state = panel_text(m, parent(parent(pending_.path)) + ".ToggleInterface.ToggleElement.ValueSmallContainer.ValueText"), buttons = bindings(m, pending_.path);
                if (!state.empty()) line += L", " + state;
                if (!buttons.empty()) line += L", " + buttons;
            }
            say(line + other_settings(m, pending_.path), true);
        }
        return;
    }
    for (const auto& [path, text] : m.texts)
        if (is_title(m.name, path) && has_word(text.value) && is_shown(m, path) && (text.value != m.title || last_focus_movie_ != pending_.movie)) {
            m.title = text.value;
            add_part(parts, text.value);
            break;
        }
    const bool main_menu = m.name == "ui_s_MainMenuWorld";
    if (main_menu) {
        const std::wstring header = menu_header();
        if (!header.empty() && header != m.title) add_part(parts, header);
        m.title = header;
    }
    if (m.name == "ui_s_GearAIFighter") {  // the fourth page of the fighter is a movie of its own; its heading is in the first one
        const std::wstring page = gear_page();
        if (page != m.title) add_part(parts, page);
        m.title = page;
    }
    if (const std::wstring page = options_page(m); page != options_page_) {  // the tabs are in another movie, and the item comes before they are said
        options_page_ = page;
        const bool own = page.empty() || m.name == "ui_s_OptionsModule";  // the tab itself has the cursor and says this anyway
        if (!own) parts.insert(parts.begin(), page);
        if (!own && parts.size() > 1 && page.compare(0, parts[1].size(), parts[1]) == 0) parts.erase(parts.begin() + 1);  // "CONTROLS, 3 of 8", then the page's own "CONTROLS"
    }
    if (m.name == "ui_k_KombatKard") {  // another page: all its figures are new, also those that are equal by chance
        m.spoken.clear();
        mark_groups(m, "BaseElements.StatsPageInterface", true, now);
    }
    learn_fighters(m);
    bool found = false;
    size_t place = 0;  // of the description
    if (m.name == "ui_i_movelist")  // the kind of moves before the move
        std::stable_partition(pending_.clips.begin(), pending_.clips.end(), [](const std::string& clip) { return clip.find("PageNavLayer") != std::string::npos; });
    if (m.name == "ui_s_GearTabs")  // the page before the piece of gear
        std::stable_partition(pending_.clips.begin(), pending_.clips.end(), [](const std::string& clip) { return clip.find("HeaderVis.Title_") != std::string::npos; });
    for (const std::string& clip : pending_.clips) {
        if (fills_closed_pages(m.name) && !is_shown(m, clip)) continue;  // closed in the meantime
        const std::string item = item_of(m, clip);
        const bool leaderboard = m.name == "ui_o_Leaderboards" && item.find("RowGridNav.Row") != std::string::npos;
        std::vector<std::wstring> line = leaderboard ? leaderboard_row(m, item) : gear_item(m, item);
        if (line.empty()) line = binding_item(m, item);
        if (line.empty()) line = kard_item(m, item);
        if (line.empty() && !leaderboard) {
            line = companions_of(m, item, true);
            const auto own = texts_under(m, item), others = companions_of(m, item, false);
            line.insert(line.end(), own.begin(), own.end());
            line.insert(line.end(), others.begin(), others.end());
        }
        size_t grid = item.find("InventoryGrid.Item_");
        if (grid == std::string::npos) grid = item.find("InventoryRecommended.RecommendedItem_");
        if (grid != std::string::npos)  // pictures; the name is beside them
            if (const std::wstring name = panel_text(m, item.substr(0, grid) + "InventoryPreview.PreviewItemName.text"); !name.empty()) line.insert(line.begin(), name);
        const std::vector<std::wstring> context = move_context(m, item);
        line.insert(line.begin(), context.begin(), context.end());
        // Without a text there is only the place; which item it is comes from the card beside it, if any.
        const std::wstring position = position_of(m, item);
        std::vector<std::wstring> states = states_of(m, item);
        if (const auto kind = m.labels.find(item + ".FocusElement"); m.name == "ui_s_GearTabs" && kind != m.labels.end() && kind->second == "header") states.clear();  // "FATALITIES", a heading
        if (grid != std::string::npos) {  // grey, and why; and the description also when it is the same item in the other list
            if (const std::wstring reason = panel_text(m, item.substr(0, grid) + "InventoryLockedReason.InventoryLockedReasonText.text"); !reason.empty()) {
                states.erase(std::remove(states.begin(), states.end(), L"locked"), states.end());
                states.push_back(reason);
            }
            if (const std::wstring about = panel_text(m, item.substr(0, grid) + "InventoryPreview.PreviewItemDescription.text"); !about.empty()) states.push_back(about);
        }
        if (line.empty() && position.empty() && (states.empty() || text_of_cursor(m.name, m.texts))) continue;
        found = true;
        line.insert(line.end(), states.begin(), states.end());
        const size_t before = parts.size();
        for (const std::wstring& part : line) add_part(parts, part);
        for (const std::wstring& prompt : gear_prompts(m, item)) parts.push_back(prompt);
        if (parts.size() > before) place = parts.size();  // the main menu lights up a card and its name; the second adds nothing
        if (!position.empty() && std::find(parts.begin(), parts.end(), position) == parts.end()) parts.push_back(position);  // not add_part: "1 of 3" is no part of "1 of 30"
    }
    other_settings(m, {});  // what they are now
    item_parts_ = parts;
    last_clips_ = pending_.clips;
    last_focus_movie_ = pending_.movie;
    if (!found) return;
    item_spoken_ = now;
    mark_groups(m, button_line(m), false, now);
    mark_fact(m, "PanelVis.Panel.PanelType.ActiveLessonVis.Box.LessonRewardVis.Reward.LessonRewardText", now);
    add_details(pending_.movie, m, parts, place, now);
    if (main_menu)  // its descriptions are in another movie
        for (auto& [id, other] : movies_) if (other.name == "ui_s_MainMenuModules") add_details(id, other, parts, place, now);
    if (m.name == "ui_s_MenuHub")  // the same: what a kind of lessons gives
        for (auto& [id, other] : movies_) if (other.name == "ui_s_TutorialHUBDetails") {
            mark_fact(other, "PanelVis.Panel.PanelType.CategoryRewardVis.CategoryReward.RewardText", now);
            add_details(id, other, parts, place, now);
        }
    for (const std::string& clip : pending_.clips)  // long, so after everything else
        if (const std::wstring buttons = bindings(m, item_of(m, clip)); !buttons.empty()) parts.push_back(buttons);
    say(joined(parts), interrupt);
}

// ---- fight ------------------------------------------------------------------

void Reader::fight_text(Movie& m, const std::string& path, const std::wstring& value, uint32_t now) {
    if (m.name == "ui_i_HUD_Health") {
        const auto known = m.texts.find(path);
        if (ends_with(path, "timerVis.timer.text") && known != m.texts.end() && known->second.order && known->second.value != value) fighting_ = true;
        if (ends_with(path, "timerVis.timer.text")) round_timer(m, path, value);
        return;
    }
    for (int side = 0; side < 2; ++side) {
        if (!starts_with(path, side ? "sideMessages.rightComboCounter." : "sideMessages.leftComboCounter.")) continue;
        Combo& combo = m.combo[side];
        if (path.find("hitAmount") != std::string::npos) combo.hits = value;
        else if (path.find("damageAmount") != std::string::npos) combo.damage = value.size() > 3 && value.compare(value.size() - 3, 3, L".00") == 0 ? value.substr(0, value.size() - 3) : value;
        else return;
        combo.last = now;
    }
}

// The round timer, as the user chose (2026-12-16): half time, 10 seconds, 5 seconds, then 3, 2, 1, nothing else.
// Each HUD movie is taken as one match, its first value as the start. The timer stops during scenes, so a call is made when a value goes past its mark, once a round.
// Only in fights where the time matters (user, 2026-12-19, for Injustice 2: "only for that one mode that needed the timer"): short limits set by a
// modifier or an option (a first value of 60 or less, or a jump). Mortal Kombat 11's usual limit is 90.
void Reader::round_timer(Movie& m, const std::string& path, const std::wstring& value) {
    if (value.empty() || !std::all_of(value.begin(), value.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; })) return;
    const int now_left = std::stoi(value);
    const bool shown_at_all = now_left > 0;
    if (m.timer_last < 0 || (now_left > m.timer_last && (now_left == m.timer_start || m.timer_last == 0))) {  // a new match, or a new round
        if (m.timer_last < 0) m.timer_matters = shown_at_all && now_left <= 60;
        m.timer_start = now_left;
        m.timer_last = now_left;
        m.timer_said.clear();
        return;
    }
    const int before = m.timer_last;
    m.timer_last = now_left;
    if (now_left > before || before - now_left >= 5) {  // time added (pickups, modifiers) or cut: the limit is part of the fight
        m.timer_matters = true;
        if (before - now_left >= 5 && before == m.timer_start) { m.timer_start = now_left; m.timer_said.clear(); return; }  // a modifier set a new limit at the start
        for (auto it = m.timer_said.begin(); it != m.timer_said.end();) it = *it < now_left ? m.timer_said.erase(it) : std::next(it);  // marks below the new value can come again
        if (now_left > before && timer_calls_ && !demo_) say(L"Time added, " + std::to_wstring(now_left) + L" seconds", false);
        return;
    }
    if (!m.timer_matters) return;
    const auto shown = m.labels.find(parent(parent(path)));  // "timerVis": "Off" in practice
    if (now_left == before || now_left == 0 || !timer_calls_ || demo_ || in_lesson() || (shown != m.labels.end() && is_hidden_label(shown->second))) return;
    const int half = m.timer_start > 21 ? m.timer_start / 2 : -1;
    int mark = -1;  // the lowest mark passed by this step
    for (int at : {half, 10, 5, 3, 2, 1})
        if (at > 0 && before > at && now_left <= at && !m.timer_said.count(at)) mark = mark < 0 || at < mark ? at : mark;
    if (mark < 0) return;
    for (int at : {half, 10, 5, 3, 2, 1}) if (at >= mark) m.timer_said.insert(at);
    if (mark == half) say(L"Half time, " + std::to_wstring(now_left) + L" seconds", false);
    else if (mark >= 5) say(std::to_wstring(mark) + L" seconds", false);
    else say(std::to_wstring(mark), false);
}

void Reader::fight_label(Movie& m, const std::string& clip, const std::string& label, uint32_t now) {
    if (m.name == "ui_i_HUD_SuperMeter") {
        if (clip == "_root" || clip.empty()) m.side = label == "right" ? 2 : label == "left" ? 1 : m.side;
        if (leaf(clip).find("FillSec") != std::string::npos && m.side == options_.player) bars_due_ = now ? now : 1;
        return;
    }
    if (clip == "attractLogo") { demo_ = !is_hidden_label(label); return; }
    if (demo_) return;
    for (int side = 0; side < 2; ++side) {
        if (clip != (side ? "sideMessages.rightComboCounter" : "sideMessages.leftComboCounter")) continue;
        Combo& combo = m.combo[side];
        if (label == "start") {
            // The hit that starts the counter has just been reported, so it is known who is being hit.
            combo.attacker = last_contact_.time && now - last_contact_.time < 1000 ? 1 - last_contact_.victim : -1;
            combo.open = true;
            combo.last = now;
        }
        if (label == "finish") say_combo(combo);
        return;
    }
    if (m.name == "ui_i_HUD_Health" && leaf(clip) == "superMove") {  // the Fatal Blow: "Start" when it can be used, "CoolDown" after a miss, "Spent" after a hit
        const int side = clip.find("rightPlayer") != std::string::npos;
        const bool ready = label == "start" || label == "loop";
        if (ready && !m.fatal_blow[side] && options_.meter && !in_lesson()) say(side == me() ? L"Fatal Blow ready" : L"Opponent Fatal Blow ready", false);
        m.fatal_blow[side] = ready;
        return;
    }
    if (m.name == "ui_i_HUD_Health" && label == "buildon" && options_.fight_messages) {  // drawn letters, no text
        if (leaf(clip) == "finishHim") {
            const auto who = m.labels.find(clip + ".finishType");
            finish_due_ = now ? now : 1;
            finish_her_ = who != m.labels.end() && who->second == "her";
        }
        if (leaf(clip) == "mercy") say(L"Mercy", false);
    }
    // How the fight ended is drawn as well; beside it stands only who won.
    if (options_.fight_messages && (label == "buildon" || label == "brutebuildon")) {
        if (m.name == "ui_i_HUD_General" && ends_with(clip, "winGraphic.fatality")) say(L"Fatality", false);
        if (m.name == "ui_i_HUD_Health" && leaf(clip) == "brutality" && label == "brutebuildon") say(L"Brutality", false);
        if (m.name == "ui_i_HUD_Friendship" && clip == "friendshipVis") say(L"Friendship", false);
    }
    if (m.name == "ui_i_HUD_Health" && leaf(clip) == "finishType") finish_her_ = label == "her";
    for (int side = 0; side < 2; ++side) {
        if (side == me() && starts_with(clip, side ? "HUDBase.interactableRight" : "HUDBase.interactableLeft") && leaf(clip) == "transitionIconVis" && label == "on") {
            const std::string base = side ? "HUDBase.interactableRight." : "HUDBase.interactableLeft.";
            for (const char* button : {"buildOnButton.button.text", "freeRunButton.button.text"})
                if (const auto text = m.texts.find(base + button); text != m.texts.end() && has_word(text->second.value)) { say(L"Interact, " + text->second.value, false); return; }
            say(L"Interact", false);
            return;
        }
    }
    if (is_shown_label(label)) mark_groups(m, clip, true, now);
}

std::wstring Reader::field(const Movie& m, const char* fragment) const {
    for (const auto& [path, text] : m.texts)
        if (has_fragment(path, fragment) && has_word(text.value)) return text.value;
    return {};
}

// Full sections of one of the two meters; -1 while nothing is known of it.
int Reader::meter_bars(int player, bool offensive) const {
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_i_HUD_SuperMeter" || m.side != player) continue;
        int bars = 0, known = 0;
        for (const auto& [clip, label] : m.labels)
            if (starts_with(leaf(clip), offensive ? "offenseFillSec" : "defenseFillSec")) { ++known; bars += label == "full"; }
        if (known) return bars;
    }
    return -1;
}

void Reader::say_combo(Combo& combo) {
    const bool open = combo.open;
    combo.open = false;
    if (!open || demo_ || !options_.combos || !has_word(combo.hits)) return;
    std::wstring line = combo.attacker < 0 ? L"Combo, " : combo.attacker == me() ? L"" : L"Opponent ";
    line += has_letter(combo.hits) ? combo.hits : combo.hits + (combo.hits == L"1" ? L" hit" : L" hits");
    if (has_word(combo.damage)) line += L", " + (has_letter(combo.damage) ? combo.damage : combo.damage + L" damage");
    say(line, false);
}

void Reader::tick_fight(Movie& m, uint32_t now) {
    for (int side = 0; side < 2; ++side)
        if (m.combo[side].open && now - m.combo[side].last >= kComboLostMs) say_combo(m.combo[side]);  // the game did not close it; scenes of supers pause for many seconds between hits
}

std::wstring Reader::fight_status() const {
    std::vector<std::wstring> line;
    if (options_.position && position_) if (const std::wstring where = position_(); !where.empty()) line.push_back(where + L".");
    const Movie* hud = nullptr;
    for (const auto& [id, m] : movies_) if (m.name == "ui_i_HUD_Health") hud = &m;
    const std::wstring shown[2] = {hud ? field(*hud, "top.leftPlayer.healthHP.hpLeft.text") : L"", hud ? field(*hud, "top.rightPlayer.healthHP.hpRight.text") : L""};
    for (const int side : {me(), 1 - me()}) {
        const std::wstring value = health_[side] >= 0 ? percent(health_[side]) : shown[side];
        if (value.empty()) continue;
        line.push_back((side == me() ? L"You " : L"Opponent ") + value);
        if (hud && hud->fatal_blow[side]) line.back() += L", Fatal Blow ready";
    }
    for (const int player : {options_.player, 3 - options_.player}) {
        const int offensive = meter_bars(player, true), defensive = meter_bars(player, false);
        if (offensive < 0 && defensive < 0) continue;
        std::wstring meter = player == options_.player ? L"Meter" : L"Opponent meter";
        if (offensive >= 0) meter += L" offensive " + std::to_wstring(offensive);
        if (defensive >= 0) meter += L" defensive " + std::to_wstring(defensive);
        line.push_back(meter);
    }
    for (const int side : {me(), 1 - me()}) {  // fights of teams: one mark for each life, the lost ones closed
        const std::string bar = side ? "HUDBase.top.rightPlayer.stockBar" : "HUDBase.top.leftPlayer.stockBar";
        const auto stock = hud ? hud->labels.find(bar) : std::map<std::string, std::string>::const_iterator();
        if (!hud || stock == hud->labels.end() || !starts_with(stock->second, "stock") || stock->second == "stock0") continue;
        int lives = 0;
        bool known = false;
        for (int i = 0; i < 8; ++i)
            if (const auto mark = hud->labels.find(bar + ".marker" + std::to_string(i)); mark != hud->labels.end()) { known = true; lives += is_shown_label(mark->second); }
        if (known) line.push_back((side == me() ? L"Your team lives " : L"Opponent team lives ") + std::to_wstring(lives));
    }
    for (const auto& [id, m] : movies_)  // Erron Black's: "x 8"
        if (m.name == "ui_i_HUD_SuperMeter" && m.side == options_.player)
            for (const char* text : {"bCountLeft.text", "bCountRightJust.text"})
                if (const std::wstring bullets = panel_text(m, std::string("vis.gauge.ERR_Bullet.Err_BulletCounterVis.bCountTextFlip.") + text); !bullets.empty()) { line.push_back(L"Bullets " + bullets); break; }
    for (const auto& [id, m] : movies_)
        if (const std::wstring frames = m.name == "ui_i_PracticeHUD" ? frame_data(m) : L""; !frames.empty()) line.push_back(frames);
    if (const std::wstring time = hud ? field(*hud, "timerVis.timer.text") : L""; !time.empty()) line.push_back(L"Time " + time);
    return joined(line);
}

// ---- whether a fight runs ----------------------------------------------------

void Reader::menu_over_fight(uint32_t now) {
    if (!fighting_) return;
    fighting_ = false;
    ++menus_over_fight_;
    menu_over_since_ = now ? now : 1;
}

// The pause menu is the list menu with the fight darkened behind it. The lists before and after the fights, in the same
// file, play "Off" without ever having darkened anything.
void Reader::pause_menu(bool shown, uint32_t now) {
    const bool was = pause_menu_;
    pause_menu_ = shown;
    if (shown) return menu_over_fight(now);
    if (!was) return;
    // Back in the fight: the menu has nothing more to say.
    moves_due_ = false;
    pending_ = {};
    for (auto& [id, m] : movies_)
        if (m.name == "ui_i_movelist" || m.name == "ui_s_ListMenu" || m.name == "ui_i_PauseLoadout") m.due.clear();
    if (stop_) stop_();
    menu_over_since_ = 0;
}

// Practice and tutorials have no round timer, so the timer alone does not tell that a fight runs.
void Reader::set_round(bool running, float x1, float x2, uint32_t now) {
    const bool moved = std::fabs(x1 - round_x_[0]) > 0.5f || std::fabs(x2 - round_x_[1]) > 0.5f;
    round_x_[0] = x1;
    round_x_[1] = x2;
    if (!running || fighting_ || pause_menu_) return;
    if (std::none_of(movies_.begin(), movies_.end(), [](const auto& m) { return m.second.name == "ui_i_HUD_Health"; })) return;
    // Nothing tells when another menu closes: the fighters move again. They may still do so for a moment while it opens.
    constexpr uint32_t kMenuOpensMs = 1000;
    if (menu_over_since_ && (!moved || now - menu_over_since_ < kMenuOpensMs)) return;
    menu_over_since_ = 0;
    fighting_ = true;
}

// ---- timing and the speech button --------------------------------------------

// The damage of a single hit (asked for by a tester, 2026-12-16; off by default). The game's combo counter starts at the
// second hit, so a hit is said when no other unblocked hit on the same fighter follows within 1.4 seconds (the
// second hit of a combo in Injustice 2 came at most 1.3 seconds after the first). Blocked hits are not said.
constexpr uint32_t kComboGapMs = 1400;
void Reader::contact(int victim, float damage, bool blocked, uint32_t now) {
    if (victim < 0 || victim > 1) return;
    last_contact_ = {victim, blocked, now ? now : 1};
    if (blocked) return;
    LoneHit& hit = lone_hit_[victim];
    if (hit.hits && now - hit.last < kComboGapMs) ++hit.hits;
    else hit = {now, now, 1, damage};
    hit.last = now;
}

void Reader::tick(uint32_t now) {
    for (int victim = 0; victim < 2; ++victim) {
        LoneHit& hit = lone_hit_[victim];
        if (!hit.hits || now - hit.last < kComboGapMs) continue;
        const bool lone = hit.hits == 1 && hit.damage > 0 && hit.damage < 1.5f;
        const float damage = hit.damage;
        hit = {};
        if (!lone || !single_hits_ || demo_) continue;
        wchar_t figure[48];
        std::swprintf(figure, 48, L"%.1f percent", damage * 100);
        say((victim == me() ? L"Opponent's hit, " : L"Hit, ") + std::wstring(figure), false);
    }
    uint32_t settle = kSettleMs;
    if (const auto m = movies_.find(pending_.movie); pending_.active && m != movies_.end() && m->second.refilled && now - m->second.refilled < 500) settle = kMenuPageMs;
    if (pending_.active && (now - pending_.last >= settle || now - pending_.since >= kMaxWaitMs)) {
        const auto m = movies_.find(pending_.movie);
        if (m != movies_.end()) {
            if (!pending_.value) menu_over_fight(now);
            announce(m->second, now, !(rewards_said_ && now - rewards_said_ < kRewardsMs && m->second.name == "ui_s_ListMenu"));
            rewards_said_ = 0;
        }
        pending_ = {};
    }
    for (auto& [id, m] : movies_) {
        if (m.name == "ui_i_HUD_General") tick_fight(m, now);
        if (!m.due.empty()) tick_groups(id, m, now);
        tick_bindings(id, m, now);
        if (m.name == "ui_i_TutorialWindows") tick_lesson(m, now);
        if (m.name == "ui_s_LegalDocumentViewer") tick_document(m, now);
        if (m.name == "ui_i_movelist") tick_moves(m, now);
        tick_practice(m, now);
    }
    if (box_closed_ && now - box_closed_ >= kBoxClosedMs) {  // back on the line where the box came up, unless it led somewhere else
        const uint32_t closed = box_closed_;
        box_closed_ = 0;
        const auto m = movies_.find(last_focus_movie_);
        if (m != movies_.end() && !fighting_ && !pending_.active && item_spoken_ < closed && !last_clips_.empty() && std::all_of(last_clips_.begin(), last_clips_.end(), [&](const std::string& clip) {
                for (std::string around = clip; !around.empty(); around = around == "_root" ? "" : parent(around).empty() ? "_root" : parent(around)) {
                    const auto label = m->second.labels.find(around);
                    if (m->second.invisible.count(around) || (label != m->second.labels.end() && is_hidden_label(label->second))) return false;
                }
                return std::find(m->second.focus.begin(), m->second.focus.end(), clip) != m->second.focus.end(); })) {
            pending_ = {true, false, m->first, now, now, last_clips_, {}};
            announce(m->second, now, false);
            pending_ = {};
        }
    }
    if (finish_due_ && now - finish_due_ >= kMeterSettleMs) {  // whether it is him or her is set beside it
        finish_due_ = 0;
        if (!demo_) say(finish_her_ ? L"Finish her" : L"Finish him", true);
    }
    if (bars_due_ && now - bars_due_ >= kMeterSettleMs) {
        bars_due_ = 0;
        const int offensive = meter_bars(options_.player, true), defensive = meter_bars(options_.player, false);
        if (is_fighting() && options_.meter && !in_lesson()) {  // only a meter that filled up is news
            if (offensive > offensive_said_ && offensive > 0) say(L"Offensive " + std::to_wstring(offensive), false);
            if (defensive > defensive_said_ && defensive > 0) say(L"Defensive " + std::to_wstring(defensive), false);
        }
        offensive_said_ = offensive;
        defensive_said_ = defensive;
    }
    for (int side = 0; side < 2; ++side) {
        if (health_[side] < 0 || !is_fighting()) { quarter_[side] = 4; quarter_since_[side] = 0; continue; }
        const int quarter = std::min(4, static_cast<int>(health_[side] * 4 + 0.999f));
        if (quarter >= quarter_[side]) { if (!quarter_since_[side]) quarter_[side] = quarter; continue; }
        if (!quarter_since_[side]) quarter_since_[side] = now;
        if (now - quarter_since_[side] < kHealthSettleMs) continue;
        quarter_[side] = quarter;
        quarter_since_[side] = 0;
        if (options_.health_steps) say((side == me() ? L"You " : L"Opponent ") + percent(health_[side]), false);
    }
    if (button_down_ && !button_used_ && now - button_since_ >= kHoldMs) { button_used_ = true; repeat(); }
}

void Reader::speech_button(bool down, uint32_t now) {
    if (down == button_down_) return;
    button_down_ = down;
    if (down) { button_since_ = now; button_used_ = lesson_uses_select(); return; }  // the game shows its demonstration
    if (button_used_) return;
    const std::wstring status = is_fighting() ? fight_status() : L"";
    if (status.empty()) return repeat();
    sink_(status, true);
}

void Reader::read_screen() {
    if (read_document() || (!lesson_parts().empty() && lesson_command(LessonMove::All))) return;
    const auto m = movies_.find(last_focus_movie_);
    if (is_fighting())
        if (const auto moves = tagged_moves(); !moves.empty()) return say(L"Tagged moves: " + joined(moves), true);
    std::vector<std::wstring> all;
    const auto collect = [&](const Movie& movie) {
        std::vector<std::pair<uint32_t, std::wstring>> found;
        for (const auto& [path, text] : movie.texts)
            if (has_word(text.value) && !is_coordinates(path) && is_shown(movie, path)) found.push_back({text.order, text.value});
        std::sort(found.begin(), found.end());
        for (const auto& part : found) add_part(all, part.second);
    };
    if (m != movies_.end()) collect(m->second);
    else
        for (const auto& [id, movie] : movies_)
            if (!starts_with(movie.name, "ui_i_HUD_")) collect(movie);
    all.empty() ? sink_(L"Nothing to read", true) : say(joined(all), true);
}

void Reader::repeat() {
    if (const std::wstring lesson = lesson_now(); !lesson.empty()) return sink_(spoken_tokens(lesson), true);
    bool first = true;
    for (const std::wstring& line : history_) { sink_(line, first); first = false; }
}

std::wstring Reader::spoken_tokens(const std::wstring& raw) const {
    std::wstring text = replace_tokens(raw, [this](const std::wstring& token) {
        const auto shown = tokens_.find(token);
        if (shown == tokens_.end()) return button_name(token);
        // "Towards" became an arrow for the side the fighter stood on at that moment; the word stays right.
        // "Away" is drawn with the same arrows: it becomes "TowardsRight" on the left side.
        const auto direction = [](const std::wstring& name) { return name.compare(0, 7, L"Towards") == 0 || name.compare(0, 4, L"Away") == 0; };
        return button_name(direction(token) && direction(shown->second) ? token : shown->second);
    });
    // "[koin] Koins are awarded": a picture before its own word.
    for (const std::wstring& twice : {std::wstring(L"Koins"), std::wstring(L"Soul Fragments"), std::wstring(L"Hearts"), std::wstring(L"Time Krystals")})
        for (size_t at; (at = text.find(twice + L" " + twice)) != std::wstring::npos;) text.erase(at, twice.size() + 1);
    // "Down,Toward,X": a comma without a space is no pause. "12,000" stays.
    std::wstring out;
    for (size_t i = 0; i < text.size(); ++i) {
        out += text[i];
        if (text[i] == L',' && i + 1 < text.size() && text[i + 1] != L' ' && !(i && std::iswdigit(text[i - 1]) && std::iswdigit(text[i + 1]))) out += L' ';
    }
    return out;
}

void Reader::say(const std::wstring& raw, bool interrupt) {
    if (collect_) { if (has_word(raw)) collect_->push_back(raw); return; }
    std::wstring text = spoken_tokens(raw);
    text.erase(0, text.find_first_not_of(L' '));  // "[Daily]DAILY CHALLENGES" without its picture
    if (!has_word(text)) return;
    if (interrupt) history_.clear();
    if (history_.size() < 8) history_.push_back(text);
    sink_(text, interrupt);
}

}  // namespace mka
