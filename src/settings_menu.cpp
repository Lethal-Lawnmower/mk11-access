// SPDX-License-Identifier: GPL-3.0-only
#include "settings_menu.h"

#include <algorithm>

namespace mka {

SettingsMenu::SettingsMenu(std::vector<MenuRow> rows, Say say, Changed changed, Save save)
    : rows_(std::move(rows)), say_(std::move(say)), changed_(std::move(changed)), save_(std::move(save)) {}

std::wstring SettingsMenu::value_text(const MenuRow& row) const {
    if (row.kind == MenuRow::Toggle) return row.value ? L"On" : L"Off";
    if (row.kind == MenuRow::Slider) return std::to_wstring(row.value) + L"%";
    return row.choices[row.value - row.first];
}

void SettingsMenu::say_row(const std::wstring& before) {
    const MenuRow& row = rows_[focus_];
    say_(before + row.label + L", " + value_text(row) + L", " + std::to_wstring(focus_ + 1) + L" of " +
         std::to_wstring(rows_.size()));
}

void SettingsMenu::open() {
    if (open_) return;
    open_ = true; ++version_;
    say_row(L"Accessibility settings. ");
}

void SettingsMenu::close() {
    if (!open_) return;
    open_ = false; ++version_;
    const bool saved = !dirty_ || save_(rows_);
    say_(!saved ? L"Settings closed, but they could not be saved" : dirty_ ? L"Settings saved and closed" : L"Settings closed");
    if (saved) dirty_ = false;
}

void SettingsMenu::set(int value) {
    MenuRow& row = rows_[focus_];
    if (row.kind == MenuRow::Slider) value = std::clamp(value, 0, 100);
    if (value != row.value) { row.value = value; dirty_ = dirty_ || !row.key.empty(); ++version_; changed_(row); }
    say_(value_text(row));  // also at the end of a slider, so the key is never silent
}

void SettingsMenu::command(Command command) {
    if (!open_ || command == None) return;
    MenuRow& row = rows_[focus_];
    const int count = static_cast<int>(rows_.size());
    const auto go = [&](int to) { focus_ = (to + count) % count; ++version_; say_row(L""); };
    switch (command) {
        case Up: return go(focus_ - 1);
        case Down: return go(focus_ + 1);
        case First: return go(0);
        case Last: return go(count - 1);
        case Back: return close();
        case Help: return say_(row.help);
        case Default: return set(row.standard);
        case Accept: if (row.kind == MenuRow::Slider) return say_(value_text(row)); [[fallthrough]];
        case Left: case Right: {
            const int step = command == Left ? -1 : 1;
            if (row.kind == MenuRow::Toggle) return set(!row.value);
            if (row.kind == MenuRow::Slider) return set(row.value + step * 5);
            const int n = static_cast<int>(row.choices.size());
            return set(row.first + (row.value - row.first + step + n) % n);
        }
        default: return;
    }
}

MenuView SettingsMenu::view() const {
    MenuView view;
    view.open = open_; view.version = version_; view.focus = focus_;
    view.title = L"Accessibility settings";
    view.help = rows_[focus_].help;
    view.keys = L"Left/Right: change    Y / F1: explain    X / Delete: default    B / Esc: save and close";
    for (const MenuRow& row : rows_)
        view.lines.push_back({row.label, value_text(row), row.kind == MenuRow::Slider ? row.value : -1});
    return view;
}

namespace {
enum : uint16_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kStart = 0x10, kSelect = 0x20, kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000 };
constexpr int kStickOn = 20000, kStickRest = 9000, kTriggerRest = 30;
constexpr uint32_t kFirstRepeat = 450, kNextRepeat = 120;

int direction_of(const PadInput& pad) {
    if (pad.buttons & kUp) return kUp;
    if (pad.buttons & kDown) return kDown;
    if (pad.buttons & kLeft) return kLeft;
    if (pad.buttons & kRight) return kRight;
    if (pad.ly > kStickOn) return kUp;
    if (pad.ly < -kStickOn) return kDown;
    if (pad.lx < -kStickOn) return kLeft;
    if (pad.lx > kStickOn) return kRight;
    return 0;
}
bool sticks_moved(const PadInput& p) {
    for (int v : {int(p.lx), int(p.ly), int(p.rx), int(p.ry)}) if (v > kStickRest || v < -kStickRest) return true;
    return false;
}
}  // namespace

SettingsMenu::Command PadRouter::filter(int index, PadInput& pad, uint32_t now, bool menu_open, bool may_open,
                                        bool& wants_open, bool& refused, bool& chord) {
    State& s = pads_[index];
    const uint16_t pressed = pad.buttons & ~s.last;
    s.last = pad.buttons;
    auto command = SettingsMenu::None;
    wants_open = refused = false;

    if (menu_open) {
        const int direction = direction_of(pad);
        bool step = false;
        if (!s.was_open) {
            s.direction = direction; s.repeat_at = now + kFirstRepeat;  // a direction held while opening is not a step
        } else if (direction != s.direction) {
            s.direction = direction; s.repeat_at = now + kFirstRepeat; step = direction != 0;
        } else if (direction && static_cast<int32_t>(now - s.repeat_at) >= 0) {
            s.repeat_at = now + kNextRepeat; step = true;
        }
        if (s.was_open) {
            if (pressed & kB) command = SettingsMenu::Back;
            else if ((pressed & kStart) && (pad.buttons & kSelect)) command = SettingsMenu::Back;
            else if (pressed & kA) command = SettingsMenu::Accept;
            else if (pressed & kY) command = SettingsMenu::Help;
            else if (pressed & kX) command = SettingsMenu::Default;
            else if (step) command = direction == kUp ? SettingsMenu::Up : direction == kDown ? SettingsMenu::Down
                                   : direction == kLeft ? SettingsMenu::Left : SettingsMenu::Right;
        }
    } else if ((pressed & kStart) && (pad.buttons & kSelect)) {
        s.chord = true;
        (may_open ? wants_open : refused) = true;
    }
    s.was_open = menu_open;
    if (!(pad.buttons & kSelect)) s.chord = false;
    chord = s.chord || menu_open;

    // Whatever was down while the menu had the pad stays hidden until it is let go.
    if (menu_open || wants_open) {
        s.withheld = pad.buttons; s.sticks_withheld = s.triggers_withheld = true;
    } else {
        if (refused) s.withheld |= kStart;
        s.withheld &= pad.buttons;
        if (!sticks_moved(pad)) s.sticks_withheld = false;
        if (pad.left_trigger < kTriggerRest && pad.right_trigger < kTriggerRest) s.triggers_withheld = false;
    }
    if (s.sticks_withheld) pad.lx = pad.ly = pad.rx = pad.ry = 0;
    if (s.triggers_withheld) pad.left_trigger = pad.right_trigger = 0;
    pad.buttons &= ~s.withheld;
    return command;
}

bool KeyGate::pass(unsigned key, bool up, bool menu_open) {
    bool& held = game_holds_[key & 0xFF];
    if (up) { const bool known = held; held = false; return known; }
    if (menu_open) return false;
    held = true;
    return true;
}

}  // namespace mka
