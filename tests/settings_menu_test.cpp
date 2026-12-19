// SPDX-License-Identifier: GPL-3.0-only
// The settings menu with a controller: first its own rules, then as the game asks the controllers.
#include "game_pad.h"
#include "settings_menu.h"
#include <cstdio>
#include <cstdlib>
using namespace mka;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
int main() {
    std::wstring said; int changes = 0, saves = 0;
    std::vector<MenuRow> rows = {
        {MenuRow::Toggle, L"Fight", L"Combos", L"Combos", L"Help text", 1, 1, {}},
        {MenuRow::Slider, L"Audio", L"Distance", L"Distance sound volume", L"h", 95, 70, {}},
        {MenuRow::Choice, L"Fight", L"Player", L"Your side", L"h", 1, 1, {L"Left", L"Right"}, 1}};
    SettingsMenu m(rows, [&](const std::wstring& t) { said = t; }, [&](const MenuRow&) { ++changes; }, [&](const std::vector<MenuRow>&) { ++saves; return true; });
    PadRouter r; KeyGate k; bool want, refused, chord; uint32_t t = 1000;
    const auto feed = [&](uint16_t b, int16_t ly = 0, bool may = true, int pad = 0) {
        PadInput p{b, 0, 0, 0, ly, 0, 0};
        const auto c = r.filter(pad, p, t, m.is_open(), may, want, refused, chord);
        if (want) m.open();
        m.command(c); t += 16; return p;
    };
    CHECK(feed(0x20).buttons == 0x20);                        // Select alone reaches the game
    CHECK(!chord);
    CHECK(feed(0x30, 0, false).buttons == 0x20 && refused);   // in a fight: refused, Start hidden
    CHECK(feed(0x30, 0, true).buttons == 0x20 && !want);      // no repeat while held
    CHECK(feed(0x20).buttons == 0x20); feed(0);
    feed(0x20); CHECK(feed(0x30).buttons == 0 && want && chord && m.is_open());
    CHECK(said == L"Accessibility settings. Combos, On, 1 of 3");
    CHECK(feed(0x30).buttons == 0); feed(0);
    CHECK(feed(2).buttons == 0); CHECK(said == L"Distance sound volume, 95%, 2 of 3");
    feed(0); feed(8); CHECK(said == L"100%"); feed(0); feed(8); CHECK(said == L"100%" && changes == 1);
    for (int i = 0; i < 60; ++i) feed(4);                     // held 0.96 s: 1 step + repeats
    CHECK(said == L"70%" || said == L"75%"); feed(0);
    CHECK(feed(0, -32768).ly == 0); CHECK(said == L"Your side, Left, 3 of 3"); feed(0);
    feed(8); CHECK(said == L"Right"); feed(0); feed(0x4000); CHECK(said == L"Left"); feed(0);
    feed(2); CHECK(said == L"Combos, On, 1 of 3"); feed(0); feed(0x8000); CHECK(said == L"Help text"); feed(0);
    CHECK(feed(0, 0, true, 1).buttons == 0);
    CHECK(feed(0x1000, 0, true, 1).buttons == 0); CHECK(said == L"Off");  // second pad held A
    CHECK(feed(0x2000).buttons == 0 && !m.is_open() && saves == 1 && said == L"Settings saved and closed");
    CHECK(feed(0x2000).buttons == 0);                         // B still held: not a "back" for the game
    CHECK(feed(0x1000, 0, true, 1).buttons == 0);
    feed(0); CHECK(feed(0x2000).buttons == 0x2000);
    feed(0, 0, true, 1); CHECK(feed(0x1000, 0, true, 1).buttons == 0x1000);
    CHECK(k.pass('W', false, false)); CHECK(!k.pass('S', false, true));
    CHECK(k.pass('W', true, true)); CHECK(!k.pass('S', true, false)); CHECK(k.pass('S', false, false));
    // The game's own button code, the same for XInput and DirectInput pads.
    const uint32_t every = 0x2EFFF;
    CHECK(pad_to_game(every, pad_from_game(every, {})) == every);                       // nothing is lost on the way
    CHECK(pad_to_game(0x10000 | every, PadInput{}) == 0x10000);                         // an unknown bit stays
    CHECK(pad_from_game(0x300, {}).buttons == 0x30);                                    // Select and Start
    const auto poll = [&](uint32_t code, int16_t lx = 0) {
        PadInput p = pad_from_game(code, {lx, 0, 0, 0});
        const auto c = r.filter(2, p, t, m.is_open(), true, want, refused, chord);
        if (want) m.open();
        m.command(c); t += 16; return pad_to_game(code, p);
    };
    CHECK(poll(0x100) == 0x100);
    CHECK(poll(0x300) == 0 && m.is_open());
    CHECK(poll(0x8800) == 0); CHECK(poll(0x2) == 0); CHECK(poll(0x2) == 0);
    CHECK(poll(0x80) == 0 && !m.is_open()); CHECK(poll(0x80) == 0); CHECK(poll(0) == 0); CHECK(poll(0x80) == 0x80);
    std::puts("settings menu tests passed");
}
