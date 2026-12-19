// SPDX-License-Identifier: GPL-3.0-only
// Accessibility settings menu: rows, input rules and spoken text. No Windows or
// Direct3D in here, so it can be tested anywhere. Not thread-safe; the caller locks.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace mka {

struct MenuRow {
    enum Kind { Toggle, Slider, Choice } kind;
    std::wstring section, key;  // place in the .ini file
    std::wstring label, help;
    int value, standard;
    std::vector<std::wstring> choices;  // Choice only; the stored value is index + first
    int first = 0;
};

// What the renderer needs. Copied out under the lock, drawn without it.
struct MenuView {
    bool open = false;
    uint32_t version = 0;
    std::wstring title, help, keys;
    struct Line { std::wstring label, value; int percent; };  // percent -1: no bar
    std::vector<Line> lines;
    int focus = 0;
};

class SettingsMenu {
public:
    enum Command { None, Up, Down, Left, Right, Accept, Back, Help, Default, First, Last };
    using Say = std::function<void(const std::wstring&)>;       // always interrupts
    using Changed = std::function<void(const MenuRow&)>;        // apply now
    using Save = std::function<bool(const std::vector<MenuRow>&)>;  // on closing
    SettingsMenu(std::vector<MenuRow> rows, Say say, Changed changed, Save save);
    void load(std::vector<MenuRow> rows) { rows_ = std::move(rows); }  // before the first opening
    void open();
    void close();
    bool is_open() const { return open_; }
    void command(Command command);
    MenuView view() const;
    const std::vector<MenuRow>& rows() const { return rows_; }
private:
    std::wstring value_text(const MenuRow& row) const;
    void say_row(const std::wstring& before);
    void set(int value);
    std::vector<MenuRow> rows_;
    Say say_; Changed changed_; Save save_;
    bool open_ = false, dirty_ = false;
    int focus_ = 0;
    uint32_t version_ = 0;
};

// Decides which controller buttons the menu takes and which the game still sees.
struct PadInput {
    uint16_t buttons; uint8_t left_trigger, right_trigger; int16_t lx, ly, rx, ry;
};
class PadRouter {
public:
    // Changes `pad` to what the game may see. `may_open` false = a running fight.
    // `refused` is set when the chord was pressed while opening is not allowed.
    // `chord` is true while Select belongs to the chord: skip the speech button then.
    SettingsMenu::Command filter(int index, PadInput& pad, uint32_t now, bool menu_open, bool may_open,
                                 bool& wants_open, bool& refused, bool& chord);
private:
    struct State {
        uint16_t last = 0, withheld = 0;
        bool sticks_withheld = false, triggers_withheld = false, chord = false, was_open = false;
        int direction = 0; uint32_t repeat_at = 0;
    } pads_[4];
};

// Raw keyboard events: the game must see a release for every press it saw, and
// no press the menu used. Returns true when the game may see the event.
class KeyGate {
public:
    bool pass(unsigned key, bool up, bool menu_open);
private:
    bool game_holds_[256] = {};
};

}  // namespace mka
