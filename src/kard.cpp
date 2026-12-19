// SPDX-License-Identifier: GPL-3.0-only
// Fighters that cannot be chosen, and the Kombat Kard's pages: histories, match replays, medallions. Both need the names of
// the pictures the game puts into a screen, "cell_SCORPION_lock": the grid has no other sign that a fighter is greyed out.
#include <algorithm>

#include "paths.h"
#include "reader.h"
#include "screens.h"

namespace mka {
namespace {
// "#MainlineManaged.UI.ui_ps_CharacterImages.cell_Scorpion_lock.tga" gives "cell_scorpion_lock".
std::string picture_name(const std::string& raw) {
    std::string name = raw.size() > 4 && raw.compare(raw.size() - 4, 4, ".tga") == 0 ? raw.substr(0, raw.size() - 4) : raw;
    if (const size_t before = name.find_last_of("/.\\"); before != std::string::npos) name.erase(0, before + 1);
    for (char& c : name) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return name;
}
bool ends(const std::string& text, const std::string& end) { return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0; }
}  // namespace

void Reader::image_set(uintptr_t id, const std::string& name, const std::string& raw_clip, const std::string& image) {
    movie(id, name).images[canonical(raw_clip)] = picture_name(image);
}

// The cell under one player's cursor: "new", "installing", and whether the fighter can be chosen at all.
// The program loads "_lock" for a fighter the player does not have and "_cs" for one that is not out, else the plain picture.
std::vector<std::wstring> Reader::fighter_states(const Movie& m, int side) const {
    std::vector<std::wstring> out;
    for (const std::string& clip : m.focus) {
        const size_t frame = clip.rfind(".highlightP" + std::to_string(side ? side : 1));
        if (frame == std::string::npos || !has_fragment(clip, "cells.Cell_#.Cell")) continue;
        const std::string cell = clip.substr(0, frame);
        if (const auto image = m.images.find(cell + ".cellImage"); image != m.images.end()) {
            if (ends(image->second, "_lock")) out.push_back(L"locked");
            else if (ends(image->second, "_cs")) out.push_back(L"not available");
        }
        for (const std::wstring& state : states_of(m, cell)) if (std::find(out.begin(), out.end(), state) == out.end()) out.push_back(state);
        break;
    }
    return out;
}

// Match replays show the fighters only as pictures. Their names are learned from the pages that show the same picture beside a name.
void Reader::learn_fighters(const Movie& m) {
    if (!is_kard(m.name)) return;
    for (const auto& [clip, image] : m.images)
        for (const auto& [picture, field] : {std::pair<const char*, const char*>{".CharacterPortrait", ".CharacterNameText"}, {".CharacterImage", ".CharacterText"}})
            if (ends(clip, picture))
                if (const auto text = m.texts.find(clip.substr(0, clip.size() - std::string(picture).size()) + field); text != m.texts.end() && !text->second.value.empty()) fighters_[image] = text->second.value;
}

std::wstring Reader::fighter_in(const Movie& m, const std::string& clip) const {
    const auto image = m.images.find(clip);
    const auto name = image == m.images.end() ? fighters_.end() : fighters_.find(image->second);
    return name == fighters_.end() ? std::wstring() : name->second;
}

// Each line is one part, so that equal figures in it are all said.
std::vector<std::wstring> Reader::kard_item(const Movie& m, const std::string& item) const {
    // "kombatKard" on the player's own page, "KombatKard" on another player's.
    const size_t line_at = is_kard(m.name) ? item.find("ombatKard.grid.item") : std::string::npos;
    if (line_at == std::string::npos) return {};
    const std::string panel = item.substr(0, item.find('.', line_at + 19)) + ".detailsPanel.";
    const auto text = [&](const std::string& path) { return panel_text(m, path); };
    std::wstring line;
    const auto add = [&](const std::wstring& part) { if (!part.empty()) line += (line.empty() ? L"" : L", ") + part; };
    const auto figure = [&](const std::string& heading, const std::string& value) {
        const std::wstring head = text(panel + heading), figures = text(value);
        if (!figures.empty()) add(head.empty() ? figures : head + L": " + figures);
    };
    const auto season = [&](const std::string& row) {
        add(text(row + ".SeriesText.Text"));
        add(text(row + ".RankText.Text"));
        figure("DataVis.KLData.PointsHeaderText", row + ".PointsText.Text");
        if (const std::wstring fighter = fighter_in(m, row + ".CharacterPortrait"); !fighter.empty()) add(text(panel + "DataVis.KLData.CharacterHeaderText") + L": " + fighter);
    };

    if (has_fragment(item, "CharGrid.Char_#")) {
        add(text(item + ".LineItem.CharacterNameText"));
        figure("CharGridVis.WinLossHeaderText", item + ".LineItem.WinLossText");
        figure("CharGridVis.UsageHeaderText", item + ".LineItem.UsageText");
    } else if (has_fragment(item, "MRData.Match_#")) {
        const std::string row = item + ".FocusElement.";
        add(text(row + "ModeText"));
        const std::wstring first = fighter_in(m, row + "P1Portrait"), second = fighter_in(m, row + "P2Portrait");
        if (!first.empty() && !second.empty()) add(first + L" versus " + second);
        add(text(row + "ResultText"));
        figure("DataVis.MRData.OpponentHeaderText", row + "OpponentText");
        figure("DataVis.MRData.OpponentHeaderText", row + "OpponentModule.gamertag.gamertagText.text");
        std::wstring date = text(row + "DateText");
        if (const size_t dash = date.find(L'-'); dash != std::wstring::npos) date.replace(dash, 1, L" ");
        add(date);
    } else if (has_fragment(item, "KLData.History_#")) {
        season(item + ".History");
    } else if (has_fragment(item, "detailsPanel.Akkolade_#")) {
        add(text(panel + "ActiveAkkolade.TitleText"));
        add(text(panel + "ActiveAkkolade.QtyText"));
        add(text(panel + "ActiveAkkolade.DescriptionText"));
    } else if (item.size() + 14 == panel.size()) {  // the line itself, its page beside it
        const std::wstring title = text(item + ".focusElement.title.Text");
        const auto has = [&](const std::string& part) { const auto found = m.texts.lower_bound(panel + part); return found != m.texts.end() && found->first.compare(0, panel.size() + part.size(), panel + part) == 0; };
        if (title.empty()) return {};
        std::vector<std::wstring> out = {title};
        const auto next = [&] { if (!line.empty()) out.push_back(line); line.clear(); };
        if (!has("CharGridVis.") && !has("DataVis.") && !has("ActiveAkkolade.")) {
            // Figures under two headings, the second from the third figure on, then the fighters played most. The medallions here
            // are pictures with a number and without a name; the last page has the names.
            for (int i = 0; i < 24; ++i) {
                if (i == 0 || i == 2) { add(text(panel + (i ? "Title_1.Text" : "Title_0.Text"))); next(); }
                const std::string stat = panel + "Stat_" + std::to_string(i);
                figure("Stat_" + std::to_string(i) + ".TitleText", stat + ".QtyText");
                next();
            }
            add(text(panel + "MostPlayedCharacter.Text"));
            next();
            for (const char* fighter : {"MainCharacter", "MinorCharacter_2", "MinorCharacter_3"}) {
                add(text(panel + fighter + ".CharacterText"));
                if (line.empty()) continue;
                figure("MainCharacter.GamesTextName", panel + fighter + ".GamesText");
                figure("MainCharacter.WinRatioTitle", panel + fighter + ".WinRatioText");
                next();
            }
            return out;
        }
        for (const char* field : {"KomingSoonVis.KomingSoon.text", "EmptyPromptVis.Prompt.Text"}) { add(text(panel + field)); next(); }
        add(text(panel + "DataVis.KLData.ActiveHeaderText"));
        season(panel + "DataVis.KLData.ActiveHistory");
        next();
        // Whether the cursor can go to the past seasons is not known, so they are said with the page.
        for (int i = 0; i < 5; ++i) { season(panel + "DataVis.KLData.History_" + std::to_string(i) + ".History"); next(); }
        return out;
    }
    if (line.empty()) return {};
    return {line};
}

// A long list on the Kard shows some rows; its scroll bar tells which part of the whole these are (7 rows of 37 fighters: 18.9).
std::wstring Reader::kard_position(const Movie& m, const std::string& item) const {
    if (!is_kard(m.name)) return {};
    for (const auto& [row, list] : {std::pair<const char*, const char*>{"CharGrid.Char_", "CharGrid.Char_"}, {"Match_", "Match_"}}) {
        const size_t at = item.find(row), digits = at + std::string(list).size();
        if (at == std::string::npos || item.find('.', digits) != std::string::npos) continue;
        const std::string bar = item.substr(0, at) + "Scrollbar";
        const auto part = m.bars.find(bar + ".Meter");
        const auto state = m.labels.find(bar);
        if (part == m.bars.end() || state == m.labels.end() || state->second != "on") return {};
        const float size = part->second.second - part->second.first;
        int rows = 0;
        while (rows < 20 && m.texts.count(item.substr(0, digits) + std::to_string(rows) + (item[at] == 'M' ? ".FocusElement.ModeText" : ".LineItem.CharacterNameText"))) ++rows;
        if (size <= 0 || size >= 100 || !rows) return {};
        const int whole = static_cast<int>(rows * 100 / size + 0.5f), first = static_cast<int>(part->second.first * whole / 100 + 0.5f);
        return std::to_wstring(first + std::atoi(item.c_str() + digits) + 1) + L" of " + std::to_wstring(whole);
    }
    return {};
}

}  // namespace mka
