// SPDX-License-Identifier: GPL-3.0-only
// The Kustomize pages of a fighter: variations, gear, kosmetics, abilities, augments and the AI's behavior
// ("ui_s_Gear..." movies). Their texts are written in an order that makes no sense when heard, so the order is set here.
#include <algorithm>
#include <set>

#include "paths.h"
#include "reader.h"
#include "screens.h"

namespace mka {

// The slot that shows the piece `item` of the parts list, or nothing.
std::string Reader::gear_slot_beside(const Movie& m, const std::string& item) const {
    const bool skin = has_fragment(item, "PaletteGrid.Palette_#");  // a colored square without a name
    std::wstring name = panel_text(m, item + ".FocusElement.LockState.GearIcon.PartName.text");
    if (name.empty()) name = panel_text(m, item + ".FocusElement.headerName.headerText.text");
    if (name.empty() && !skin) return {};
    for (const char* end : {".FocusElement.ItemText.text", ".IconPreview.ItemText.text"}) {
        const std::string field = end;
        for (const auto& [path, value] : m.texts) {
            if (!ends_with(path, field) || !has_fragment(path, "TabsContainer.Tab_#.Tab.Slot_#") || !is_shown(m, path)) continue;
            const std::string slot = path.substr(0, path.size() - field.size());
            const auto state = m.labels.find(slot);
            if (skin ? state != m.labels.end() && state->second == "selected" : value.value == name) return slot;
        }
    }
    return {};
}

std::vector<std::wstring> Reader::gear_item(const Movie& m, const std::string& item) const {
    std::vector<std::wstring> out;
    if (m.name.compare(0, 9, "ui_s_Gear") != 0) return out;
    const auto text = [&](const std::string& field) { return panel_text(m, item + "." + field); };
    const auto add = [&](const std::wstring& part) { if (!part.empty()) out.push_back(part); };
    const auto is = [&](const std::string& clip, const char* label) { const auto l = m.labels.find(item + "." + clip); return l != m.labels.end() && l->second == label; };

    // The variations are a ring of cards that move under a fixed frame. The name stands below, also for "CREATE KUSTOM VARIATION".
    if (has_fragment(item, "cardPanner.cardList.card#")) {
        add(panel_text(m, "lodaoutPanel.loadoutName"));
        const std::wstring slot = text("slotNumber");
        if (out.empty()) add(slot);
        // Which card is under the frame is certain only while number and name agree.
        const bool same = !out.empty() && (slot.empty() || out[0].compare(0, slot.size(), slot) == 0);
        if (same && is("defaultStar", "on")) add(L"default");
        if (same && (is("cardFrame", "locked") || is("cardImageVis", "navlocked"))) add(L"locked");
    }
    if (has_fragment(item, "IconsGrid.IconsGridItem_#")) add(L"Icon");  // pictures without a text
    if (has_fragment(item, "AIFighterGrid.Attribute_#")) { add(text("AttributeName.text")); add(text("BarNumber.text")); }
    // The list of one slot's pieces. All about the piece stands in the slot beside it; certain only while both have the same name.
    if (has_fragment(item, "PartsList.Part_#") || has_fragment(item, "PaletteGrid.Palette_#")) {
        add(text("FocusElement.LockState.GearIcon.PartName.text"));
        if (out.empty()) add(text("FocusElement.headerName.headerText.text"));
        if (const std::string slot = gear_slot_beside(m, item); !slot.empty()) {
            if (out.empty()) add(panel_text(m, slot + ".FocusElement.ItemText.text"));
            std::set<std::wstring> about_slot(out.begin(), out.end());  // its own name and what else it can hold, not the piece
            for (const char* field : {".FocusElement.SlotText.text", ".SlotText.text"}) about_slot.insert(panel_text(m, slot + field));
            for (const char* type : {"type0", "type1", "type2"})
                for (const char* field : {".ItemText.text", ".EquippedText.text"}) about_slot.insert(panel_text(m, slot + ".FocusElement." + type + field));
            for (const std::wstring& part : gear_item(m, slot)) if (!about_slot.count(part)) add(part);
        }
    }
    // Pictures; what is chosen stands beside them.
    if (has_fragment(item, "CategoryVis.Filter_#")) add(panel_text(m, parent(item) + ".titleText"));
    if (has_fragment(item, "SortsGrid.Sort_#")) add(panel_text(m, parent(parent(item)) + ".typeText"));
    if (has_fragment(item, "AugmentsGrid.Augment_#")) {
        add(text("FocusElement.AugmentTitle.AugmentTitle.text"));
        add(text("FocusElement.AugmentSlot.Slot.Text"));
        for (const auto& [field, word] : {std::pair{"AugmentsAvailable", L" available"}, std::pair{"AugmentsUsed", L" used"}})
            if (const std::wstring number = text(std::string("FocusElement.AugmentQuantityVis.") + field + ".quantityText"); !number.empty()) add(number + word);
    }
    if (has_fragment(item, "TabsContainer.Tab_#.Tab.Slot_#")) {
        const auto state = m.labels.find(item);
        const bool list_open = state != m.labels.end() && state->second == "selected";
        // The preview and the box below belong to the open list; closed, they keep the last piece that was looked at.
        const auto add_field = [&](const std::string& field) { if (list_open || (!starts_with(field, "IconPreview.") && !starts_with(field, "requirementBox."))) add(text(field)); };
        for (const char* field : {"FocusElement.SlotText.text", "SlotText.text", "FocusElement.ItemText.text", "IconPreview.ItemText.text", "FocusElement.RarityRibbon.RarityText.text", "IconPreview.RarityRibbon.RarityText.text"}) add_field(field);
        for (const char* type : {"type0", "type1", "type2"}) {
            add(text(std::string("FocusElement.") + type + ".ItemText.text"));
            add(text(std::string("FocusElement.") + type + ".EquippedText.text"));
        }
        std::wstring sockets;
        for (int i = 0; i < 3 && is_shown(m, item + ".FocusElement.AugmentSocketsVis"); ++i) {
            const std::string socket = "FocusElement.AugmentSocketsVis.Socket_" + std::to_string(i);
            const std::wstring title = text(socket + ".SocketFocusSequence.AugmentTitle.text"), progress = text(socket + ".SocketFocusSequence.ProgressText.text");
            std::wstring line = is(socket, "locked") ? L"locked" : title;
            if (!progress.empty()) line += (line.empty() ? L"" : L" ") + progress;
            if (!line.empty()) sockets += (sockets.empty() ? L" " : L"; ") + line;
        }
        if (!sockets.empty()) add(text("FocusElement.AugmentSocketsVis.AugmentSocketsTitle.titleText") + L":" + sockets);
        for (const char* field : {"FocusElement.UnlockData.UnlockTitle.text", "FocusElement.UnlockData.UnlockDescription.text", "FocusElement.UnlockData.PremiumShopUnlockData.PremiumBuyTimer.text",
                                  "FocusElement.UnlockData.PremiumShopUnlockData.PremiumBuyPrompt.text", "requirementBox.box.reqText.text", "requirementBox.box.descText.text",
                                  "requirementBox.PremiumShopUnlockData.PremiumBuyTimer.text", "requirementBox.PremiumShopUnlockData.PremiumBuyPrompt.text"}) add_field(field);
    }
    if (has_fragment(item, "Tab.Ability_#") || ends_with(item, "Tab.ActiveAbility")) {
        add(text("FocusElement.ItemText.text"));
        add(text("FocusElement.NoAbilityEquipped.text"));
        if (const std::wstring slots = text("FocusElement.SlotCost.slotCostDesc.numText"); !slots.empty()) add(slots + L" " + text("FocusElement.SlotCost.slotCostDesc.slotText"));
        for (const char* field : {"FocusElement.ContentVis.AbilityDescription.text", "FocusElement.ContentVis.MoveData.MoveDataButtonsText.text", "FocusElement.ContentVis.MoveDataButtonsText.text",
                                  "FocusElement.ContentVis.ReqDescription.text", "FocusElement.SlotCost.warningText.Text"}) add(text(field));
    }
    return out;
}

// The page of the fighter that is open, as the heading above all of them says it.
std::wstring Reader::gear_page() const {
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_s_GearTabs") continue;
        for (const std::string& clip : m.focus) {
            if (clip.find("HeaderVis.Title_") == std::string::npos) continue;
            std::vector<std::wstring> parts = texts_under(m, clip);
            if (parts.empty()) return {};
            parts.push_back(position_of(m, clip));
            return joined(parts);
        }
    }
    return {};
}

// What the player has for the fighter under the cursor. It stands beside the fighter, in a movie of its own.
std::wstring Reader::fighter_summary(const std::wstring& fighter) {
    std::vector<std::wstring> out, augments;
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_s_GearCharacterSummary" || fighter.empty() || panel_text(m, "ScreenVis.TitleMain.text") != fighter) continue;
        const auto add = [&](const std::string& row, std::vector<std::wstring>& list) {
            const std::wstring name = panel_text(m, row + ".ItemNameText.text");
            std::wstring number = panel_text(m, row + ".ItemNumText.text");
            if (name.empty() || number.empty()) return;
            if (const size_t secret = number.find(L"/?"); secret != std::wstring::npos) number.erase(secret);  // "2/???": the game does not tell how many there are
            const auto news = m.labels.find(row + ".newNotification");
            list.push_back(name + L" " + number + (news != m.labels.end() && news->second == "on" ? L" new" : L""));
        };
        for (int i = 0; i < 9; ++i) add("ScreenVis.ItemRow_" + std::to_string(i), out);
        for (int i = 0; i < 6; ++i) add("ScreenVis.Augment_" + std::to_string(i), augments);
        // All fighters share the augments, so they are said once and after a change.
        if (const std::wstring line = joined(augments); !line.empty() && line != augments_said_) {
            augments_said_ = line;
            out.push_back(panel_text(m, "ScreenVis.TitleRow_2.text") + L": " + line);
        }
        break;
    }
    return joined(out);
}

// The buttons below a piece of gear. Each is said once for each visit, as on the other pages.
std::vector<std::wstring> Reader::gear_prompts(Movie& m, const std::string& item) {
    std::vector<std::wstring> out;
    if (!button_hints_ || m.name != "ui_s_GearTabs" || (!has_fragment(item, "TabsContainer.Tab_#.Tab.Slot_#") && !has_fragment(item, "PartsList.Part_#") && !has_fragment(item, "PaletteGrid.Palette_#"))) return out;
    const std::string slot = has_fragment(item, "TabsContainer.Tab_#.Tab.Slot_#") ? item : gear_slot_beside(m, item);
    for (int i = 0; i < 3; ++i) {
        const std::string prompt = slot + ".ButtonPromptsVis.ButtonPrompts.Prompt_" + std::to_string(i);
        const auto state = m.labels.find(prompt);
        if (state != m.labels.end() && (state->second == "disabled" || state->second == "hide")) continue;
        if (const std::wstring line = panel_text(m, prompt + ".disabled.text"); !line.empty() && m.hints.insert(line).second) out.push_back(line);
    }
    return out;
}

// These movies are filled, and their cursor is set, long before they are opened.
void Reader::gear_opened(uintptr_t id, Movie& m, const std::string& clip, const std::string& label, uint32_t now) {
    if ((m.name.compare(0, 9, "ui_s_Gear") != 0 && !is_kard(m.name)) || (label != "buildon" && !starts_with(label, "buildon0") && !starts_with(label, "buildon1") && !starts_with(label, "buildon2")) || m.focus.empty() || (pending_.active && (pending_.movie != id || pending_.value))) return;
    std::vector<std::string> seen = pending_.active ? pending_.clips : std::vector<std::string>();
    for (const std::string& focus : m.focus)
        if ((clip == "_root" || focus.compare(0, clip.size() + 1, clip + ".") == 0) && is_shown(m, focus) && std::find(seen.begin(), seen.end(), focus) == seen.end()) seen.push_back(focus);
    if (!seen.empty()) pending_ = {true, false, id, now, now, seen, {}};
}

}  // namespace mka
