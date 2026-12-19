// SPDX-License-Identifier: GPL-3.0-only
// The controller settings. Which button does what stands in a grid beside the list. The cursor enters it only while a preset is edited,
// so the buttons of a preset are read with the preset itself.
#include <algorithm>
#include <cwctype>

#include "paths.h"
#include "reader.h"
#include "screens.h"

namespace mka {
namespace {

constexpr int kGridItems = 14;  // the movies have fourteen, a controller uses eight of them
constexpr uint32_t kSettleMs = 120;

bool is_controls(const std::string& movie) { return movie == "ui_s_QlocControllerConfig" || movie == "ui_s_ControllerConfig"; }
// The grid is the row after the last one of the list; the PC version has one row more, the input device.
int grid_row(const std::string& movie) { return movie == "ui_s_QlocControllerConfig" ? 10 : 9; }

// "….Elements." of the player whose list this is.
std::string list_of(const std::string& path) {
    const size_t at = path.find(".Elements.LineItem_");
    return at == std::string::npos ? std::string() : path.substr(0, at + 10);
}
std::string grid_of(const std::string& movie, const std::string& path) {
    const std::string list = list_of(path);
    return list.empty() ? list : list + "LineItem_" + std::to_string(grid_row(movie)) + ".FocusElement.";
}

}  // namespace

bool is_binding_row(const std::string& movie, const std::string& clip) {
    return is_controls(movie) && ends_with(clip, ".LineItem_" + std::to_string(grid_row(movie)));
}

bool Reader::is_preset(const Movie& m, const std::string& path) const {
    if (!is_controls(m.name)) return false;
    const std::string list = list_of(path), row = list + "LineItem_" + std::to_string(grid_row(m.name) - 9);
    return !list.empty() && (path == row || path.compare(0, row.size() + 1, row + ".") == 0);
}

// "FRONT PUNCH: [!FP]". Without a button the game writes only "![".
std::wstring Reader::binding(const Movie& m, const std::string& item) const {
    const std::wstring action = panel_text(m, item + ".ActionText.Text");
    if (action.empty()) return {};
    const std::wstring button = panel_text(m, item + ".IconText.Text");
    return action + L": " + (button.empty() ? L"not assigned" : button);
}

std::wstring Reader::bindings(const Movie& m, const std::string& clip) const {
    if (!is_preset(m, clip)) return {};
    std::wstring out;
    for (int i = 0; i < kGridItems; ++i)
        if (const std::wstring one = binding(m, grid_of(m.name, clip) + "InputGrid.InputGridItem_" + std::to_string(i)); !one.empty()) out += (out.empty() ? L"" : L", ") + one;
    return out;
}

// What an item of the grid says; `hint` is how to leave it, once each time the editing begins.
std::vector<std::wstring> Reader::binding_item(Movie& m, const std::string& item) {
    if (!is_controls(m.name) || item.find(".InputGrid.InputGridItem_") == std::string::npos) return {};
    std::vector<std::wstring> out;
    if (const std::wstring own = binding(m, item); !own.empty()) out.push_back(own);
    const std::wstring leave = panel_text(m, grid_of(m.name, item) + "SecondaryText.Text");
    if (!out.empty() && !leave.empty() && m.hints.insert(leave).second) out.push_back(leave);
    return out;
}

// A new button in the grid. The action that lost it changes too, and is named as well. True: the text has been dealt with.
bool Reader::binding_text(uintptr_t id, Movie& m, const std::string& path, uint32_t now) {
    if (!is_controls(m.name) || list_of(path).empty()) return false;
    if (path == grid_of(m.name, path) + "PrimaryText.Text") m.hints.clear();  // editing begins or ends
    if (!ends_with(path, ".IconText.Text")) return false;
    const bool editing = std::any_of(m.focus.begin(), m.focus.end(), [&](const std::string& clip) { return clip.find(".InputGrid.InputGridItem_") != std::string::npos && list_of(clip) == list_of(path); });
    if (!editing || pending_.active) return false;  // another preset: said with its name
    const std::string item = path.substr(0, path.size() - 14);
    if (rebound_.movie != id) rebound_ = {id, 0, {}};
    if (std::find(rebound_.items.begin(), rebound_.items.end(), item) == rebound_.items.end()) rebound_.items.push_back(item);
    rebound_.last = now;
    return true;
}

void Reader::tick_bindings(uintptr_t id, Movie& m, uint32_t now) {
    if (rebound_.movie != id || rebound_.items.empty() || now - rebound_.last < kSettleMs) return;
    std::wstring line;
    for (const bool focused : {true, false})  // the one being edited first
        for (const std::string& item : rebound_.items)
            if ((std::find(m.focus.begin(), m.focus.end(), item) != m.focus.end()) == focused)
                if (const std::wstring one = binding(m, item); !one.empty()) line += (line.empty() ? L"" : L", ") + one;
    rebound_ = {};
    if (!line.empty()) say(line, true);
}

}  // namespace mka
