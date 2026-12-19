// SPDX-License-Identifier: GPL-3.0-only
// The move list: twelve rows that are filled again while scrolling, and the properties of the move under the cursor.
#include "reader.h"

#include "paths.h"
#include "screens.h"

namespace mka {
namespace {

constexpr uint32_t kPropertiesMs = 350;  // the game fills them in after the row
const std::string kElements = "MoveListBaseLayer.Elements.", kMoves = kElements + "GridSelectInterface.Cell_", kData = kElements + "FrameDataLayer.";

std::string label_of(const std::map<std::string, std::string>& labels, const std::string& clip) {
    const auto label = labels.find(clip);
    return label == labels.end() ? std::string() : label->second;
}

bool is_sub_row(const std::string& kind) { return kind == "bullet" || kind == "traitbullet"; }

}  // namespace

// "AIR ATTACKS" when the cursor came under another heading; the move that a variant belongs to.
std::vector<std::wstring> Reader::move_context(Movie& m, const std::string& item) {
    if (m.name != "ui_i_movelist" || !starts_with(item, kMoves)) return {};
    moves_due_ = true;
    const int own = std::atoi(item.c_str() + kMoves.size());
    const auto kind = [&](int row) { return label_of(m.labels, kMoves + std::to_string(row) + ".FocusElement"); };
    const auto text = [&](int row, const char* field) {
        const auto found = m.texts.find(kMoves + std::to_string(row) + ".FocusElement." + field + ".Text");
        return found != m.texts.end() && has_word(found->second.value) ? found->second.value : std::wstring();
    };
    std::vector<std::wstring> out;
    for (int row = own - 1; row >= 0; --row)
        if (kind(row) == "centered") {
            if (const std::wstring heading = text(row, "FocusText2"); !heading.empty() && heading != move_heading_) { move_heading_ = heading; out.push_back(heading); }
            break;
        }
    if (is_sub_row(kind(own)))
        for (int row = own - 1; row >= 0; --row) {
            if (kind(row) == "centered") break;
            if (is_sub_row(kind(row))) continue;
            if (const std::wstring name = text(row, "MoveNameLabel.TextFocus"); !name.empty()) out.push_back(name);
            break;
        }
    return out;
}

void Reader::tick_moves(const Movie& m, uint32_t now) {
    if (!moves_due_ || pending_.active || now - item_spoken_ < kPropertiesMs) return;
    moves_due_ = false;
    if (last_focus_movie_ == 0 || movies_.find(last_focus_movie_) == movies_.end() || &movies_.find(last_focus_movie_)->second != &m) return;
    std::wstring line;
    const auto add = [&](const std::wstring& part) { if (!part.empty()) line += (line.empty() ? L"" : L", ") + part; };
    // The height is a picture; its frame labels are words already.
    if (std::string height = label_of(m.labels, kData + "moveData.moveTypeImage"); !height.empty() && height != "none" && !is_digit(height[0]) && is_shown(m, kData + "moveData.moveTypeImage")) {
        height[0] = static_cast<char>(height[0] - 'a' + 'A');
        add(std::wstring(height.begin(), height.end()));
    }
    bool figures = false;  // a Fatality has eleven times "N/A"
    for (int i = 0; i < 11; ++i) {
        const std::wstring value = panel_text(m, kData + "Cell_" + std::to_string(i) + ".Text1.Text");
        figures |= !value.empty() && value != L"N/A";
    }
    for (int i = 0; i < 11 && figures; ++i) {
        const std::string cell = kData + "Cell_" + std::to_string(i);
        const std::wstring head = panel_text(m, cell + ".Text0.Text"), value = panel_text(m, cell + ".Text1.Text");
        if (!value.empty()) add((head.empty() ? head : head + L" ") + (value[0] == L'-' ? L"minus " + value.substr(1) : value));
    }
    add(panel_text(m, kData + "movePropertiesVis.moveProperties.noProps.text"));
    for (int i = 0; i < 5; ++i) add(panel_text(m, kData + "movePropertiesVis.moveProperties.PropertyItem" + std::to_string(i) + ".propertyText.text"));
    // With an augment that changes the damage: its kind ("Fire") and what that does. Only shown on that page of the panel.
    if (label_of(m.labels, kData + "frameToggle") == "augmentdata")
        for (const char* field : {"modTypeText.text", "modTypeDesc.text"}) add(panel_text(m, kData + "frameToggle." + field));
    if (label_of(m.labels, kData + "abilityMove") == "on")
        if (const auto text = m.texts.find(kData + "abilityMove.statBuffText.Text"); text != m.texts.end() && has_word(text->second.value)) add(text->second.value);
    say(line, false);
}

// Left: the figures of the last move are long and would go on over the next menu or the fight.
// The pause menu comes back without setting its cursor again, so its line is said here.
void Reader::moves_closed(uint32_t now) {
    moves_due_ = false;
    if (stop_) stop_();
    if (!pause_menu_) return;
    for (const auto& [id, m] : movies_)
        if (m.name == "ui_s_ListMenu" && !m.focus.empty()) pending_ = {true, false, id, now, now, m.focus, {}};
}

// Moves chosen to stay on the screen in the fight.
std::vector<std::wstring> Reader::tagged_moves() const {
    std::vector<std::wstring> out;
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_i_HUD_General") continue;
        const std::string side = me() ? "taggedMovesRight" : "taggedMovesLeft", list = side + ".moveFlip";
        if (label_of(m.labels, side) != "on") continue;
        const std::string input = label_of(m.labels, list) == "standingright" ? ".moveInputFlipped" : ".moveInput";
        for (int i = 0; i < 10; ++i) {
            const std::string row = std::to_string(i);
            const auto name = m.texts.find(list + ".moveName" + row + ".vis.text"), keys = m.texts.find(list + input + row + ".vis.text");
            if (name == m.texts.end() || !has_word(name->second.value) || label_of(m.labels, list + ".moveName" + row) == "off") continue;
            out.push_back(name->second.value + (keys != m.texts.end() && has_word(keys->second.value) ? L": " + keys->second.value : std::wstring()));
        }
    }
    return out;
}

}  // namespace mka
