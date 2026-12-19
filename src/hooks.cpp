// SPDX-License-Identifier: GPL-3.0-only
// Hooks on Mortal Kombat 11's Scaleform layer, pad and window. Addresses and evidence
// are in docs/engine-findings.md. The program must be one of the two known builds (build.h)
// and each site's first bytes must match; otherwise nothing is hooked.
#include "hooks.h"
#include "version.h"

#include <windows.h>
#include <xinput.h>

#include <MinHook.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <string>

#include "audio.h"
#include "build.h"
#include "crash_log.h"
#include "fight_reader.h"
#include "game_pad.h"
#include "krypt/krypt.h"
#include "krypt/list_pad.h"
#include "arena_prompt.h"
#include "log.h"
#include "memory.h"
#include "paths.h"
#include "reader.h"
#include "screens.h"
#include "settings.h"
#include "speech.h"
#include "tones.h"

namespace mka {

bool read_bytes(uintptr_t address, void* out, size_t size) {
    SIZE_T done = 0;
    return address >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, size, &done) && done == size;
}

uintptr_t read_pointer(uintptr_t address) {
    uintptr_t value = 0;
    return read_bytes(address, &value, sizeof value) ? value : 0;
}

// The addresses in the docs are offsets from the start of the program.
uintptr_t game_slide() {
    static const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    return base;
}

// Set once before anything is hooked, from the link time and size in the program's header: many functions begin alike.
static const Build* g_build = nullptr;
const Build* build() { return g_build; }

namespace hooks {
namespace {

std::mutex g_mutex;  // guards everything below that is not atomic
std::atomic<bool> g_menu_open = false;

// While the settings menu is open, the game's screens behind it stay silent.
Reader g_reader([](const std::wstring& text, bool interrupt) {
    if (!g_menu_open) speech::say(to_utf8(text), interrupt);
});
FightCues g_cues([](Cue cue, float pan, float volume, float pitch) { audio::play(make_tone(cue, pan, volume, pitch)); },
                 [](const std::wstring& text) { speech::say(to_utf8(text), false); });
ArenaPrompt g_arena[2];  // left and right player
int g_player = 1, g_arena_volume = 0;  // whose prompt is heard, and how loud in percent
std::atomic<bool> g_in_front = true;  // another program in front: no fight sounds
FightRead g_fight;  // what the last tick saw

template <typename Char>
bool read_string(uintptr_t address, std::basic_string<Char>& out) {
    constexpr size_t kMax = 1 << 20;  // a whole licence agreement is one text
    out.clear();
    while (out.size() < kMax) {
        // Stay inside one page per read so a string at the end of a mapping works.
        const size_t chunk = (0x1000 - (address & 0xFFF)) / sizeof(Char);
        Char buffer[0x1000 / sizeof(Char)];
        const size_t count = chunk ? chunk : 1;
        if (!read_bytes(address, buffer, count * sizeof(Char))) return false;
        for (size_t i = 0; i < count; ++i) {
            if (!buffer[i]) return true;
            out += buffer[i];
        }
        address += count * sizeof(Char);
    }
    log_write("text at %llx: longer than %u letters, the rest is missing", static_cast<unsigned long long>(address), static_cast<unsigned>(kMax));
    return true;
}
template <typename Char>
bool read_string(const Char* address, std::basic_string<Char>& out) { return read_string(reinterpret_cast<uintptr_t>(address), out); }

// ---- settings menu --------------------------------------------------------

std::wstring g_settings_file;

bool save_settings(const std::vector<MenuRow>& rows) {
    bool ok = true;
    for (const MenuRow& row : rows)
        if (!is_listen_row(row))
            ok = WritePrivateProfileStringW(row.section.c_str(), row.key.c_str(), std::to_wstring(row.value).c_str(), g_settings_file.c_str()) && ok;
    if (!ok) log_write("settings: not saved, error %lu", GetLastError());
    return ok;
}

void setting_changed(const MenuRow& row);

// The game shows who plays which fighter, so finding that out is the standard.
constexpr wchar_t kArenaVolume[] = L"ArenaObjectVolume", kButtonHints[] = L"ButtonHints", kTimerCalls[] = L"TimerCalls", kSingleHits[] = L"SingleHits";
std::vector<MenuRow> settings_rows() {
    std::vector<MenuRow> rows = default_settings();
    for (MenuRow& row : rows) {
        if (row.key != L"Player") continue;
        row.key = L"Side";
        row.choices.insert(row.choices.begin(), L"Automatic");
        row.first = row.value = row.standard = 0;
        row.help = L"Automatic finds out which fighter is yours, also online. With two players on this computer, choose your own side here. "
                   L"Health, meters and all fight sounds follow it.";
    }
    const auto at = std::find_if(rows.begin(), rows.end(), [](const MenuRow& row) { return row.key == L"DistanceVolume"; });
    rows.insert(at, {MenuRow::Slider, L"Fight", kArenaVolume, L"Arena object sound",
                     L"A quick rising sweep and a high ping when you can use a part of the arena.", 60, 60, {}});
    for (MenuRow& row : rows)
        if (is_listen_row(row)) for (const wchar_t* name : {L"Arena object", L"Krypt, way ahead", L"Krypt, way to the side", L"Krypt, way behind", L"Krypt, arrived", L"Krypt, chest", L"Krypt, soul spire", L"Krypt, key object",
                                                            L"Krypt, door", L"Krypt, pot or body", L"Krypt, forge or shrine", L"Krypt, danger"}) row.choices.push_back(name);
    const auto combos = std::find_if(rows.begin(), rows.end(), [](const MenuRow& row) { return row.key == L"Combos"; });
    rows.insert(combos == rows.end() ? rows.end() : combos + 1, {MenuRow::Toggle, L"Fight", kTimerCalls, L"Round timer",
                L"Says half time, 10 seconds and 5 seconds left, then 3, 2, 1.", 1, 1, {}});
    const auto timer = std::find_if(rows.begin(), rows.end(), [](const MenuRow& row) { return row.key == kTimerCalls; });
    rows.insert(timer + 1, {MenuRow::Toggle, L"Fight", kSingleHits, L"Damage of single hits",
                L"A hit that does not start a combo, a projectile for example: its damage in percent of a life bar, said a moment later.", 0, 0, {}});
    const auto krypt = [&](const wchar_t* key, const wchar_t* label, int standard, const wchar_t* help) { rows.push_back({MenuRow::Slider, L"Krypt", key, label, help, standard, standard, {}}); };
    krypt(L"BeaconVolume", L"Krypt: way sound", 70, L"Plays from the direction you have to walk, in 3D. It gets faster as you get closer.");
    krypt(L"ChestVolume", L"Krypt: chests", 40, L"A wooden knock from each closed chest within 12 metres, in 3D, duller behind walls.");
    krypt(L"SpireVolume", L"Krypt: soul spires", 40, L"A glassy shimmer from each soul spire near you.");
    krypt(L"KeyVolume", L"Krypt: levers, chains and key objects", 50, L"Two metallic notes from each of them near you.");
    krypt(L"DoorVolume", L"Krypt: doors", 30, L"A low thud from each closed door and gate near you that can be opened.");
    krypt(L"WallVolume", L"Krypt: breakable walls", 40, L"From each wall and door near you that can be broken.");
    krypt(L"ServiceVolume", L"Krypt: forge, shrine and kiosk", 40, L"Two soft notes.");
    krypt(L"BreakableVolume", L"Krypt: pots and bodies", 0, L"A short crackle. There are very many of them.");
    krypt(L"HazardVolume", L"Krypt: dangers", 60, L"A falling, rough sound, repeated quickly, where axes, pendulums and smashers are.");
    rows.push_back({MenuRow::Toggle, L"Menus", kButtonHints, L"Say what buttons do",
                    L"After an item: what the buttons of the page do, each button once.", 1, 1, {}});
    rows.push_back({MenuRow::Toggle, L"Text", L"OwnTextBox", L"Type names in the game's own box",
                    L"For the names you type, of variations for example. In Big Picture the game opens Steam's keyboard, which this mod cannot read. With this on it opens its own box instead: "
                    L"type on a computer keyboard and hear the name. Off brings Steam's keyboard back.", 0, 0, {}});
    return rows;
}

SettingsMenu g_menu(settings_rows(), [](const std::wstring& text) { speech::say(to_utf8(text), true); }, setting_changed, save_settings);

void play_sample(Cue cue, int volume, uint32_t delay_ms) {
    std::vector<float> samples(2 * (kSampleRate / 1000) * delay_ms);
    const std::vector<float> tone = make_tone(cue, 0, volume / 100.0f, 1);
    samples.insert(samples.end(), tone.begin(), tone.end());
    audio::play(std::move(samples));
}

int g_my_side = 0;  // as found in the game: 1 left, 2 right, 0 not known
Sides g_sides;

// The rows of the Krypt's sounds.
struct KryptVolume { const wchar_t* key; krypt::Noise noise; int* volume; };
std::array<KryptVolume, 9> krypt_volumes(krypt::Navigator::Options& o) {
    using krypt::Noise;
    return {{{L"BeaconVolume", Noise::Beacon, &o.beacon}, {L"ChestVolume", Noise::Chest, &o.chests}, {L"SpireVolume", Noise::Spire, &o.spires}, {L"KeyVolume", Noise::KeyObject, &o.key_objects},
             {L"DoorVolume", Noise::Door, &o.doors}, {L"WallVolume", Noise::WeakWall, &o.walls}, {L"ServiceVolume", Noise::Service, &o.services}, {L"BreakableVolume", Noise::Breakable, &o.breakables}, {L"HazardVolume", Noise::Hazard, &o.hazards}}};
}

void apply_options() {
    int player = 0;
    for (const MenuRow& row : g_menu.rows())
        if (row.key == L"Side") player = row.value;
    const bool automatic = player == 0;
    if (automatic) player = g_my_side ? g_my_side : 1;
    SpeechOptions speech = speech_options(g_menu.rows());
    FightCues::Options cues = cue_options(g_menu.rows());
    speech.player = cues.player = player;
    g_reader.set_options(speech);
    g_reader.set_sides(automatic && g_my_side, automatic && g_my_side && g_sides.online());
    g_cues.set_options(cues);
    g_player = player;
    for (const MenuRow& row : g_menu.rows()) {
        if (row.key == kArenaVolume) g_arena_volume = row.value;
        if (row.key == kButtonHints) g_reader.set_button_hints(row.value);
        if (row.key == kTimerCalls) g_reader.set_timer_calls(row.value);
        if (row.key == kSingleHits) g_reader.set_single_hits(row.value);
    }
    krypt::Navigator::Options krypt;
    for (const auto& [key, noise, volume] : krypt_volumes(krypt))
        for (const MenuRow& row : g_menu.rows()) if (row.key == key) *volume = row.value;
    krypt::set_options(krypt);
}

void find_my_side() {
    const Sides sides = read_sides();
    if (sides == g_sides) return;
    const int before = g_my_side;
    g_sides = sides;
    // The slots are taken away at the end of a match; its results still belong to the same player.
    if (sides.slot[0] >= 0 || sides.slot[1] >= 0) g_my_side = sides.mine();
    log_write("sides: slots %d %d, here %d %d, online %d, own side %d", sides.slot[0], sides.slot[1], sides.here[0], sides.here[1], sides.online(), g_my_side);
    if (before != g_my_side) g_cues.update({}, GetTickCount());  // forget where the opponent was
    apply_options();
}

// Applies a changed row at once. Sounds are heard at the volume just chosen.
void setting_changed(const MenuRow& row) {
    apply_options();
    if (is_listen_row(row)) {
        static constexpr Cue kOrder[] = {Cue::SideSwitch, Cue::OwnWall, Cue::OtherWall, Cue::High, Cue::Mid, Cue::Low, Cue::Overhead, Cue::Throw, Cue::Unblockable, Cue::Distance, Cue::ArenaObject};
        const size_t at = static_cast<size_t>(row.value - row.first), krypt = at - std::size(kOrder);
        if (at < std::size(kOrder)) play_sample(kOrder[at], 60, 1100);  // after the name
        else if (krypt < static_cast<size_t>(krypt::Noise::kCount)) krypt::sample(static_cast<krypt::Noise>(krypt), 60, 1600);
    } else if (row.section == L"Krypt") {
        krypt::Navigator::Options unused;
        for (const KryptVolume& v : krypt_volumes(unused)) if (row.key == v.key && row.value) krypt::sample(v.noise, row.value, 0);
    } else if (row.kind == MenuRow::Slider && row.value) {
        play_sample(row.key == L"WallVolume" ? Cue::OwnWall : row.key == L"HitHeightVolume" ? Cue::Mid : row.key == L"DistanceVolume" ? Cue::Distance
                    : row.key == kArenaVolume ? Cue::ArenaObject : Cue::SideSwitch, row.value, 0);
    }
}

void open_menu() {
    g_menu_open = true;
    g_menu.open();
    log_write("settings menu opened");
}

void menu_command(SettingsMenu::Command command) {
    g_menu.command(command);
    if (g_menu_open && !g_menu.is_open()) { g_menu_open = false; log_write("settings menu closed"); }
}

// Sounds and the pad go on in a running fight, so the menu must wait for a pause.
bool may_open() { return !g_reader.is_fighting(); }
void refuse_menu() { speech::say("Pause the fight first", true); }

// ---- game structures ------------------------------------------------------

constexpr uintptr_t kElementPath = 0x78, kElementPathLength = 0x80, kElementParent = 0x98, kRootScreen = 0xA0, kScreenMovie = 0x20;
constexpr uintptr_t kMovieName = 0x08;

// Where an event happened. The FGFxMovie object stands for the movie.
struct Place { uintptr_t movie = 0; std::string name, path; };

// An element knows its whole path. The root of its chain knows the screen, and that the movie.
bool find_place(uintptr_t element, Place& out) {
    if (static_cast<uint32_t>(read_pointer(element + kElementPathLength)))
        if (!read_string(read_pointer(element + kElementPath), out.path)) return false;
    for (int depth = 0; depth < 32 && element; ++depth) {
        if (const uintptr_t parent = read_pointer(element + kElementParent)) { element = parent; continue; }
        const uintptr_t screen = read_pointer(element + kRootScreen);
        out.movie = screen ? read_pointer(screen + kScreenMovie) : 0;
        return out.movie && read_string(read_pointer(out.movie + kMovieName), out.name) && !out.name.empty();
    }
    return false;
}

// ---- events ---------------------------------------------------------------

// The game repeats some calls every frame; log only what differs per target.
std::map<std::pair<uintptr_t, std::string>, std::string> g_logged;
std::atomic<bool> g_typing = false;  // a name is being entered: nothing of the box goes into the log

bool is_new(uintptr_t movie, const std::string& path, const std::string& value) {
    std::string& last = g_logged[{movie, path}];
    if (last == value && !value.empty()) return false;
    last = value;
    return true;
}

std::set<std::string> g_public;  // texts of ordinary fields

void lost_event(const char* what) {
    static std::atomic<int> count = 0;
    if (++count <= 50) log_write("%s: the clip could not be read", what);
}

void text_at(const Place& at, const std::wstring& text) {
    const std::string movie = short_movie_name(at.name);
    if (is_typed(movie, at.path)) return;
    std::lock_guard lock(g_mutex);
    if (is_coordinates(at.path)) {  // several times a second: only now and then in the log
        static uint32_t logged = 0;
        const uint32_t now = GetTickCount();
        if (!logged || now - logged > 5000) { logged = now; log_write("text  %s | %s = \"%s\"", movie.c_str(), at.path.c_str(), to_utf8(text).c_str()); }
        return g_reader.text_set(at.movie, at.name, at.path, text, now);
    }
    // During a fight this line says who paused; in the main menu it is a description.
    const bool paused_by = movie == "ui_s_ListMenu" && g_fight.present() && at.path.find("bottomLeftMsg.message") != std::string::npos;
    const bool typed_box = g_typing && movie == "ui_c_MsgBox";
    const bool account_name = paused_by || typed_box || is_account_name(movie, at.path);
    if (account_name) {
        const std::string value = to_utf8(clean_text(text));
        if (value.size() > (typed_box ? 2 : 0) && !g_public.count(value)) speech::hide_in_log(value);
    }
    else if (g_public.size() < 20000) g_public.insert(to_utf8(clean_text(text)));  // fighters stand in fields for names too
    const bool gauge = at.path.find(".energyGauge.") != std::string::npos;  // the meters in figures, many times a second
    if (!account_name && !gauge && is_new(at.movie, at.path, to_utf8(text))) log_write("text  %s | %s = \"%s\"", movie.c_str(), at.path.c_str(), to_utf8(text).c_str());
    g_reader.text_set(at.movie, at.name, at.path, text, GetTickCount());
}

void on_text(uintptr_t element, const wchar_t* value) {
    Place at;
    std::wstring text;
    if (!find_place(element, at) || (value && !read_string(value, text))) return lost_event("text");
    text_at(at, text);
}

// Two places write a text into a movie without an element.
void on_movie_text(uintptr_t movie, const char* path, const wchar_t* value) {
    Place at = {movie, {}, path};
    std::wstring text;
    if (!movie || !read_string(read_pointer(movie + kMovieName), at.name) || at.name.empty() || (value && !read_string(value, text))) return lost_event("movie text");
    text_at(at, text);
}

// The prompt does not tell where the object is, so the sound comes from the middle.
void on_arena_prompt(int side, bool on) {
    if (!g_arena[side].shown(on, GetTickCount()) || side != g_player - 1) return;
    if (!g_fight.view.live || g_fight.view.scene || !g_in_front) return;
    static int logged = 0;
    if (++logged <= 400) log_write("arena object, sound %d%%", g_arena_volume);
    if (g_arena_volume) play_sample(Cue::ArenaObject, g_arena_volume, 0);
}

// The wallet's numbers are guarded by the game, so they come from its texts, see currency.cpp.
void say_currency() {
    if (g_menu_open || g_reader.is_fighting() || !g_in_front) return;
    const std::wstring amounts = g_reader.currency();
    speech::say(amounts.empty() ? "No currency seen yet" : to_utf8(amounts), true);
}

void on_call(uintptr_t element, const std::string& method, const std::string& argument) {
    Place at;
    if (!find_place(element, at)) return lost_event("call");
    const std::string movie = short_movie_name(at.name), path = at.path + "." + method;
    if (is_typed(movie, path)) return;
    std::lock_guard lock(g_mutex);
    // Meters and timers are moved by frame number many times a second.
    const bool frame = !argument.empty() && argument.find_first_not_of("0123456789") == std::string::npos;
    const bool in_fight = movie.compare(0, 5, "ui_i_") == 0;
    if (!(frame && in_fight) && !is_account_name(movie, path) && is_new(at.movie, path, argument)) log_write("call  %s | %s (%s)", movie.c_str(), path.c_str(), argument.c_str());
    if (method == "gotoAndPlay" && (argument == "BuildOn" || argument == "BuildOff"))
        for (int side = 0; side < 2; ++side)
            if (at.path.ends_with(side ? "HUDBase.interactableRight" : "HUDBase.interactableLeft")) on_arena_prompt(side, argument == "BuildOn");
    g_reader.function_called(at.movie, at.name, path, argument, GetTickCount());
}

// Formats a Scaleform argument list. Stops at anything unknown, because the
// size of an unknown argument is unknown too.
std::string format_arguments(const char* format, va_list args) {
    std::string spec, out;
    if (!format || !read_string(format, spec)) return out;
    for (size_t i = 0; i < spec.size(); ++i) {
        if (spec[i] != '%') { out += spec[i]; continue; }
        const std::string rest = spec.substr(i + 1);
        char number[64];
        if (rest.compare(0, 1, "s") == 0 || rest.compare(0, 2, "hs") == 0) {
            std::string value;
            if (read_string(va_arg(args, const char*), value)) out += value;
            i += rest[0] == 'h' ? 2 : 1;
        } else if (rest.compare(0, 2, "ls") == 0) {
            std::wstring value;
            if (read_string(va_arg(args, const wchar_t*), value)) out += to_utf8(value);
            i += 2;
        } else if (!rest.empty() && (rest[0] == 'd' || rest[0] == 'i' || rest[0] == 'u')) {
            std::snprintf(number, sizeof number, "%d", va_arg(args, int));
            out += number;
            i += 1;
        } else if (!rest.empty() && rest[0] == 'f') {
            std::snprintf(number, sizeof number, "%g ", va_arg(args, double));
            out += number;
            i += 1;
        } else {
            return out + "...";
        }
    }
    return out;
}

// ---- hook bodies ----------------------------------------------------------

using Label = uintptr_t (*)(uintptr_t, const char*);
using Number = uintptr_t (*)(uintptr_t, uint32_t);
using WideText = uintptr_t (*)(uintptr_t, const wchar_t*);
using FlagText = uintptr_t (*)(uintptr_t, const wchar_t*, uint32_t);
using InvokeArgs = uintptr_t (*)(uintptr_t, const char*, const char*, va_list);
using LoadMovie = uintptr_t (*)(uintptr_t, const char*, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
using Destroy = uintptr_t (*)(uintptr_t);
using ReplaceTokens = uintptr_t (*)(uintptr_t, uintptr_t);
using Contact = uintptr_t (*)(uintptr_t, float, float, float, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
using LoadingText = uintptr_t (*)(uintptr_t);
using ChapterTitle = uintptr_t (*)(uintptr_t, const wchar_t*, uintptr_t);
using StoryWait = uintptr_t (*)();
using TitleCard = uintptr_t (*)(uintptr_t, const wchar_t*, uint32_t);

Label o_play_label, o_stop_at_label, o_invoke, o_set_image;
Number o_play_frame, o_stop_at_frame, o_set_visible;
WideText o_set_text, o_set_html_text;
FlagText o_set_text_flag;
LoadingText o_loading_text;
ChapterTitle o_chapter_title;
TitleCard o_title_card;
StoryWait o_story_wait;
InvokeArgs o_invoke_args;
LoadMovie o_load_movie;
Destroy o_destroy_movie;
ReplaceTokens o_replace_tokens;
Contact o_contact;

uintptr_t h_play_label(uintptr_t element, const char* label) {
    std::string name;
    if (read_string(label, name)) on_call(element, "gotoAndPlay", name);
    return o_play_label(element, label);
}
uintptr_t h_stop_at_label(uintptr_t element, const char* label) {
    std::string name;
    if (read_string(label, name)) on_call(element, "gotoAndStop", name);
    return o_stop_at_label(element, label);
}
uintptr_t h_play_frame(uintptr_t element, uint32_t frame) {
    on_call(element, "gotoAndPlay", std::to_string(frame));
    return o_play_frame(element, frame);
}
uintptr_t h_stop_at_frame(uintptr_t element, uint32_t frame) {
    on_call(element, "gotoAndStop", std::to_string(frame));
    return o_stop_at_frame(element, frame);
}
uintptr_t h_invoke(uintptr_t element, const char* name) {
    std::string method;
    if (read_string(name, method)) on_call(element, method, "");
    return o_invoke(element, name);
}
uintptr_t h_invoke_args(uintptr_t element, const char* name, const char* format, va_list args) {
    std::string method;
    if (read_string(name, method)) {
        va_list copy;
        va_copy(copy, args);
        on_call(element, method, format_arguments(format, copy));
        va_end(copy);
    }
    return o_invoke_args(element, name, format, args);
}
uintptr_t h_set_visible(uintptr_t element, uint32_t visible) {
    Place at;
    if (find_place(element, at)) {
        std::lock_guard lock(g_mutex);
        const std::string movie = short_movie_name(at.name);
        if (is_new(at.movie, at.path + " visible", visible ? "1" : "0")) log_write("show  %s | %s %u", movie.c_str(), at.path.c_str(), (unsigned)visible);
        g_reader.visible_set(at.movie, at.name, at.path, visible != 0);
    }
    return o_set_visible(element, visible);
}
// A picture by the name of its file: the only sign that a fighter is greyed out.
uintptr_t h_set_image(uintptr_t element, const char* image) {
    Place at;
    std::string name;
    if (read_string(image, name) && find_place(element, at)) {
        std::lock_guard lock(g_mutex);
        const std::string movie = short_movie_name(at.name);
        if (is_new(at.movie, at.path + " image", name)) log_write("pict  %s | %s = %s", movie.c_str(), at.path.c_str(), name.c_str());
        g_reader.image_set(at.movie, at.name, at.path, name);
    }
    return o_set_image(element, image);
}
uintptr_t h_set_text(uintptr_t element, const wchar_t* value) {
    on_text(element, value);
    return o_set_text(element, value);
}
uintptr_t h_set_html_text(uintptr_t element, const wchar_t* value) {
    on_text(element, value);
    return o_set_html_text(element, value);
}
uintptr_t h_set_text_flag(uintptr_t element, const wchar_t* value, uint32_t html) {
    on_text(element, value);
    return o_set_text_flag(element, value, html);
}
uintptr_t g_wait_movie = 0;  // under g_mutex: the story movie with the "please wait" text

uintptr_t h_loading_text(uintptr_t self) {
    {
        std::lock_guard lock(g_mutex);
        g_wait_movie = read_pointer(self + 8);
    }
    on_movie_text(read_pointer(self + 8), "_root.loadingText.anim.text", reinterpret_cast<const wchar_t*>(read_pointer(self + 0x10)));
    return o_loading_text(self);
}
uintptr_t h_chapter_title(uintptr_t movie, const wchar_t* number, uintptr_t title) {
    if (movie) {
        on_movie_text(movie, "_root.ChapterTitle.num.text", number);
        on_movie_text(movie, "_root.ChapterTitle.title.text", reinterpret_cast<const wchar_t*>(read_pointer(title)));
    }
    return o_chapter_title(movie, number, title);
}

// A scene of the story was skipped before the next part was loaded. The game may call this again and again while it waits.
uintptr_t h_story_wait() {
    {
        std::lock_guard lock(g_mutex);
        static uint32_t last = 0;
        const uint32_t now = GetTickCount();
        std::string name;
        if ((!last || now - last > 2000) && g_wait_movie && read_string(read_pointer(g_wait_movie + kMovieName), name) && !name.empty())
            g_reader.label_played(g_wait_movie, name, "_root.loadingText", "Show", now);
        last = now;
    }
    return o_story_wait();
}

// A text over a story scene, such as a place. The game picks the field by a number and moves the clip itself, past the other hooks.
uintptr_t h_title_card(uintptr_t movie, const wchar_t* text, uint32_t kind) {
    struct Card { uint32_t kind; const char *label, *path; };
    static const Card cards[] = {
        {0, "Center", "_root.TitleCardPos.TitleCard_Center.title.text"}, {2, "Left", "_root.TitleCardPos.TitleCard_Left.title.text"},
        {3, "Right", "_root.TitleCardPos.TitleCard_Right.title.text"}, {0x15, "FullScreen", "_root.TitleCardPos.TitleCard_CenterBig.title.text"},
        {0x16, "ForcedSubtitle", "_root.TitleCardPos.TitleCard_Subtitle.title.text"}};
    for (const Card& card : cards) {
        std::string name;
        if (card.kind != kind || !movie || !read_string(read_pointer(movie + kMovieName), name) || name.empty()) continue;
        {
            std::lock_guard lock(g_mutex);
            g_reader.label_played(movie, name, "_root.TitleCardPos", card.label, GetTickCount());
        }
        on_movie_text(movie, card.path, text);
    }
    return o_title_card(movie, text, kind);
}

uintptr_t h_load_movie(uintptr_t self, const char* name, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f) {
    std::string movie_name;
    read_string(name, movie_name);
    const uintptr_t movie = o_load_movie(self, name, a, b, c, d, e, f);
    std::lock_guard lock(g_mutex);
    log_write("open  %s%s", movie_name.c_str(), movie ? "" : " failed");
    if (movie) {
        std::erase_if(g_logged, [&](const auto& entry) { return entry.first.first == movie; });
        g_reader.movie_opened(movie, movie_name);
    }
    return movie;
}

uintptr_t h_destroy_movie(uintptr_t movie) {
    std::string name;
    read_string(read_pointer(movie + kMovieName), name);
    {
        std::lock_guard lock(g_mutex);
        if (movie == g_wait_movie) g_wait_movie = 0;
        log_write("close %s", name.c_str());
        std::erase_if(g_logged, [&](const auto& entry) { return entry.first.first == movie; });
        g_reader.movie_closed(movie);
    }
    return o_destroy_movie(movie);
}

// The game's std::wstring: up to 7 letters inside, more behind a pointer.
bool read_wstring(uintptr_t object, std::wstring& out) {
    uint64_t size = 0, capacity = 0;
    if (!read_bytes(object + 0x10, &size, 8) || !read_bytes(object + 0x18, &capacity, 8) || size > 8192 || capacity < size) return false;
    out.resize(size);
    return !size || read_bytes(capacity >= 8 ? read_pointer(object) : object, out.data(), size * sizeof(wchar_t));
}

// Tokens in "[...]", without those that only make space.
std::vector<std::wstring> tokens_in(const std::wstring& text) {
    std::vector<std::wstring> out;
    for (size_t at = text.find(L'['); at != std::wstring::npos; at = text.find(L'[', at + 1)) {
        const size_t end = text.find(L']', at);
        if (end == std::wstring::npos) break;
        const std::wstring token = text.substr(at + 1, end - at - 1);
        if (!token.empty() && token[0] != L'Q') out.push_back(token);
    }
    return out;
}

// The game writes "[Confirm]" and puts in the button of the device in use here.
uintptr_t h_replace_tokens(uintptr_t self, uintptr_t text) {
    std::wstring before, after;
    const bool read = read_wstring(text, before);
    const uintptr_t result = o_replace_tokens(self, text);
    if (read && before.find(L'[') != std::wstring::npos && read_wstring(text, after)) {
        const auto raw = tokens_in(before), shown = tokens_in(after);
        std::lock_guard lock(g_mutex);
        if (raw.size() != shown.size()) {
            if (is_new(0, to_utf8(before), to_utf8(after))) log_write("buttons \"%s\" became \"%s\", not understood", to_utf8(before).c_str(), to_utf8(after).c_str());
            return result;
        }
        for (size_t i = 0; i < raw.size(); ++i) {
            if (raw[i] == shown[i]) {  // a pad again after the keyboard, where [Y] was the key W
                g_reader.token_learned(raw[i], shown[i]);
                continue;
            }
            if (is_new(0, to_utf8(raw[i]), to_utf8(shown[i]))) log_write("button [%s] is [%s]", to_utf8(raw[i]).c_str(), to_utf8(shown[i]).c_str());
            g_reader.token_learned(raw[i], shown[i]);
        }
    }
    return result;
}

// Every attack that touches a fighter arrives here, blocked ones too. The damage is taken to be in the measure of the
// health; no run has shown that yet, so the raw values are logged.
uintptr_t h_contact(uintptr_t victim, float scale, float damage, float extra, uintptr_t attacker, uintptr_t blocked, uintptr_t move, uintptr_t kind, uintptr_t a,
                    uintptr_t b, uintptr_t hit, uintptr_t c, uintptr_t d) {
    {
        std::lock_guard lock(g_mutex);
        const int player = victim == g_fight.fighter[0] ? 0 : victim == g_fight.fighter[1] ? 1 : -1;
        const uint32_t height = static_cast<uint32_t>(kind);  // only the lower half of a stack place is set
        const bool held = static_cast<uint32_t>(blocked) == 1;
        static int logged = 0;
        if (++logged <= 400) log_write("contact player %d damage %.4f %.4f %.4f kind %u blocked %u, %s", player + 1, scale, damage, extra, (unsigned)height, (unsigned)static_cast<uint32_t>(blocked), describe(g_fight).c_str());
        if (player >= 0) g_cues.contact(player, attack_kind(height), held, GetTickCount());
        if (player >= 0 && g_fight.full_health[player] > 0) g_reader.contact(player, damage / g_fight.full_health[player], held, GetTickCount());
    }
    return o_contact(victim, scale, damage, extra, attacker, blocked, move, kind, a, b, hit, c, d);
}

// Entering a name, see "Text entry" in engine-findings.md. The game's own box keeps this function busy until it
// closes; Steam's keyboard only starts here.
using TextEntry = uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
TextEntry o_text_entry;

// "je" or "jmp" to the same place.
void choose_text_box(bool own) {
    static const uint8_t kAsked[] = {0x0F, 0x84}, kAlways[] = {0x90, 0xE9};
    const uintptr_t address = game_slide() + build()->own_text_box;
    uint8_t now[2] = {};
    DWORD before = 0;
    if (!read_bytes(address, now, 2) || (memcmp(now, kAsked, 2) && memcmp(now, kAlways, 2))) return log_write("text entry: unexpected code, the choice of the box is left alone");
    const uint8_t* const wanted = own ? kAlways : kAsked;
    if (!memcmp(now, wanted, 2) || !VirtualProtect(reinterpret_cast<void*>(address), 2, PAGE_EXECUTE_READWRITE, &before)) return;
    memcpy(reinterpret_cast<void*>(address), wanted, 2);
    VirtualProtect(reinterpret_cast<void*>(address), 2, before, &before);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(address), 2);
}

uintptr_t h_text_entry(uintptr_t self, uintptr_t length, uintptr_t mode, uintptr_t title, uintptr_t a, uintptr_t text, uintptr_t b, uintptr_t c) {
    std::wstring prompt;
    read_string(title, prompt);
    {
        std::lock_guard lock(g_mutex);
        bool own = false;
        for (const MenuRow& row : g_menu.rows()) if (row.key == L"OwnTextBox") own = row.value;
        choose_text_box(own);
        g_typing = true;
        g_reader.set_typing(true);
        log_write("text entry \"%s\", up to %u letters, own box %s", to_utf8(prompt).c_str(), static_cast<unsigned>(length), own ? "wanted" : "not wanted");
    }
    const uintptr_t result = o_text_entry(self, length, mode, title, a, text, b, c);
    uint32_t state = 0;
    read_bytes(game_slide() + build()->entry_state, &state, 4);  // 1 open, 3 done, 4 refused
    std::lock_guard lock(g_mutex);
    g_typing = false;
    g_reader.set_typing(false);
    log_write("text entry returned, state %u", state);
    if (state == 1) speech::say(to_utf8(clean_text(prompt)) + (prompt.empty() ? "" : ", ") + "Steam's keyboard is open. This mod cannot read it.", true);
    return result;
}

// The Krypt's player, once for each picture while one walks there.
using KryptPlayer = uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
KryptPlayer o_krypt_player;
bool g_ray_checked = false;
uintptr_t h_krypt_player(uintptr_t player, uintptr_t a, uintptr_t b, uintptr_t c) {
    const uintptr_t result = o_krypt_player(player, a, b, c);
    krypt::player_updated(player, g_ray_checked);
    return result;
}

// ---- controllers ------------------------------------------------------------

// The game asks each controller for its buttons here, once for XInput pads and once for DirectInput pads.
using PadButtons = uint32_t (*)(uintptr_t);
PadButtons o_xinput_buttons, o_direct_buttons;
PadRouter g_pads;
constexpr uintptr_t kPadSticks = 0x1A, kPadRawButtons = 0x1E8, kPadRawCross = 0x1D8;  // four int16; DirectInput only: one byte for each button, and the angle of the cross
constexpr int kLeftStickClick = 10;

struct PadSlot { uintptr_t pad = 0; PadInput now = {}; bool select = false; int right = 0; bool left_click = false, right_click = false; uint16_t cross = 0; krypt::ListPad list; };
PadSlot g_slots[4];

// The slot of a controller object. A controller that was plugged in again is a new object and takes the oldest place.
int pad_slot(uintptr_t pad) {
    static int next = 0;
    for (int i = 0; i < 4; ++i) if (g_slots[i].pad == pad) return i;
    const int slot = next;
    next = (next + 1) % 4;
    g_slots[slot] = {};
    g_slots[slot].pad = pad;
    return slot;
}

// What the mod does with a controller. The game still receives the speech button. Only while the settings menu is
// open, and until its last button is let go, the game sees a pad at rest. Returns what the game may see.
PadInput use_pad(int index, uint32_t now) {
    PadSlot& slot = g_slots[index];
    PadInput seen = slot.now;
    const bool select = seen.buttons & XINPUT_GAMEPAD_BACK;
    const bool left_click = seen.buttons & XINPUT_GAMEPAD_LEFT_THUMB, right_click = seen.buttons & XINPUT_GAMEPAD_RIGHT_THUMB;
    const auto list = slot.list.filter(seen.buttons, slot.cross, !g_menu_open && krypt::may_navigate(), now);
    if (list.opened) krypt::list(true, now);
    if (list.moved) krypt::move(list.moved == krypt::ListPad::kUp ? krypt::ListMove::Up : list.moved == krypt::ListPad::kDown ? krypt::ListMove::Down
                                : list.moved == krypt::ListPad::kLeft ? krypt::ListMove::Left : krypt::ListMove::Right);
    if (list.start) krypt::choose(now);
    if (list.closed) krypt::list(false, now);
    if (left_click && !slot.left_click && !list.start) say_currency();
    slot.left_click = left_click;
    // The right stick reads tutorials; the game uses it for nothing there.
    const int limit = slot.right ? 10000 : 20000, right = seen.ry > limit ? 1 : seen.ry < -limit ? -1 : 0;
    if (!g_menu_open) {
        if (right_click && !slot.right_click) g_reader.lesson_command(Reader::LessonMove::All);
        else if (!right_click && right && right != slot.right) g_reader.lesson_command(right > 0 ? Reader::LessonMove::Previous : Reader::LessonMove::Next);
    }
    slot.right = right;
    slot.right_click = right_click;
    bool wants_open = false, refused = false, chord = false;
    const auto command = g_pads.filter(index, seen, now, g_menu_open, may_open(), wants_open, refused, chord);
    if (wants_open) open_menu();
    if (refused) refuse_menu();
    if (command != SettingsMenu::None) menu_command(command);
    if (chord) g_reader.cancel_speech_button();
    bool before = false, held = false;
    for (const PadSlot& other : g_slots) before |= other.select;
    slot.select = select;
    for (const PadSlot& other : g_slots) held |= other.select;
    if (held || before) g_reader.speech_button(held, now);
    if (chord) g_reader.cancel_speech_button();
    if (!before && held) log_write("speech button, %s", describe(g_fight).c_str());
    seen.buttons &= static_cast<uint16_t>(~list.hidden);
    return seen;
}

// The cross alone: the game's code also counts the left stick as directions.
uint16_t cross_of(uintptr_t pad, const PadInput& input, bool direct) {
    uint32_t angle = 0;  // hundredths of a degree, clockwise from up; FFFF or more at rest
    if (direct && read_bytes(pad + kPadRawCross, &angle, 4) && (angle < 36000 || (angle & 0xFFFF) == 0xFFFF)) {
        static constexpr uint16_t kEighths[] = {1, 1 | 8, 8, 8 | 2, 2, 2 | 4, 4, 4 | 1};
        return angle < 36000 ? kEighths[(angle + 2250) / 4500 % 8] : 0;
    }
    constexpr int kTilted = 6000;
    uint16_t cross = input.buttons & 15;
    if (input.ly > kTilted) cross &= ~1;
    if (input.ly < -kTilted) cross &= ~2;
    if (input.lx < -kTilted) cross &= ~4;
    if (input.lx > kTilted) cross &= ~8;
    return cross;
}

uint32_t pad_buttons(uintptr_t pad, uint32_t code, bool direct) {
    Sticks sticks = {};
    if (!read_bytes(pad + kPadSticks, &sticks, sizeof sticks)) return code;
    const uint32_t asked = GetTickCount();
    std::lock_guard lock(g_mutex);
    static int slow = 0;  // the game stands still meanwhile
    if (const uint32_t waited = GetTickCount() - asked; waited > 5 && ++slow <= 50) log_write("pad: the game waited %u ms for the mod", static_cast<unsigned>(waited));
    const int index = pad_slot(pad);
    PadInput input = pad_from_game(code, sticks);
    uint8_t raw = 0;  // the game leaves this one out for DirectInput pads
    if (direct && read_bytes(pad + kPadRawButtons + kLeftStickClick, &raw, 1) && raw & 0x80) input.buttons |= XINPUT_GAMEPAD_LEFT_THUMB;
    // Each button once for each kind of pad: the evidence that the mod sees the controller.
    static uint16_t logged[2] = {};
    if (const uint16_t news = input.buttons & ~logged[direct]) { logged[direct] |= news; log_write("pad: %s, first use of button %04x", direct ? "DirectInput" : "XInput", news); }
    g_slots[index].now = input;
    g_slots[index].cross = cross_of(pad, input, direct);
    const PadInput seen = use_pad(index, GetTickCount());
    const Sticks shown = {seen.lx, seen.ly, seen.rx, seen.ry};
    if (memcmp(&shown, &sticks, sizeof sticks)) *reinterpret_cast<Sticks*>(pad + kPadSticks) = shown;
    return pad_to_game(code, seen);
}

uint32_t h_xinput_buttons(uintptr_t pad) { return pad_buttons(pad, o_xinput_buttons(pad), false); }
uint32_t h_direct_buttons(uintptr_t pad) { return pad_buttons(pad, o_direct_buttons(pad), true); }

// A DirectInput pad is only asked when something on it changed, so holding a button needs a clock of its own.
void tick_pads(uint32_t now) {
    for (int i = 0; i < 4; ++i)
        if (g_slots[i].pad) use_pad(i, now);
}

// Another program in front: the game stops asking, and the releases are never seen.
void forget_pads(uint32_t now) {
    for (int i = 0; i < 4; ++i)
        if (g_slots[i].pad) { g_slots[i].now = {}; g_slots[i].cross = 0; use_pad(i, now); }
}

using WindowProc = LRESULT(WINAPI*)(HWND, UINT, WPARAM, LPARAM);
WindowProc o_window_proc;
KeyGate g_keys;

void menu_key(WPARAM key, bool repeated) {
    switch (key) {
        case VK_UP: return menu_command(SettingsMenu::Up);
        case VK_DOWN: return menu_command(SettingsMenu::Down);
        case VK_LEFT: return menu_command(SettingsMenu::Left);
        case VK_RIGHT: return menu_command(SettingsMenu::Right);
    }
    if (repeated) return;
    switch (key) {
        case VK_HOME: return menu_command(SettingsMenu::First);
        case VK_END: return menu_command(SettingsMenu::Last);
        case VK_RETURN: case VK_SPACE: return menu_command(SettingsMenu::Accept);
        case VK_F1: return menu_command(SettingsMenu::Help);
        case VK_DELETE: return menu_command(SettingsMenu::Default);
        case VK_F2: case VK_ESCAPE: return menu_command(SettingsMenu::Back);
    }
}

// The game takes its keys from the ordinary messages, so keeping one back is enough.
LRESULT WINAPI h_window_proc(HWND window, UINT message, WPARAM wide, LPARAM data) {
    if (message == WM_ACTIVATEAPP) {
        g_in_front = wide != 0;
        log_write("window %s", wide ? "in front" : "in the background");
        std::lock_guard lock(g_mutex);
        if (!wide) forget_pads(GetTickCount());
    }
    if (message == WM_CHAR && g_menu_open) return 0;
    if (message == WM_KEYDOWN || message == WM_KEYUP) {
        std::lock_guard lock(g_mutex);
        const bool up = message == WM_KEYUP, repeated = data & (1 << 30), was_open = g_menu_open;
        if (!up) {
            if (was_open) menu_key(wide, repeated);
            else if (wide == VK_F2 && !repeated) may_open() ? open_menu() : refuse_menu();
            else if (wide == VK_F3 && !repeated) g_reader.read_screen();
            else if (wide == VK_F4 && !repeated) say_currency();
        }
        if (!g_keys.pass(static_cast<unsigned>(wide), up, was_open || wide == VK_F2 || wide == VK_F3 || wide == VK_F4)) return 0;
    }
    return o_window_proc(window, message, wide, data);
}

struct Site {
    const char* name;
    uintptr_t address[2];  // in the order of kBuilds
    const char* bytes;     // hex; the same in both programs
    void* detour;
    void** original;
    bool optional = false;  // without it only a part is missing
    uintptr_t here() const { return address[build() - kBuilds]; }
};

// tests/run_site_test.sh reads this table.
const Site kSites[] = {
    {"PlayLabel", {0xEE6790, 0xEE8CD0}, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 48 89 74 24", (void*)h_play_label, (void**)&o_play_label},
    {"PlayFrame", {0xEE6850, 0xEE8D90}, "48 89 5C 24 10 57 48 83 EC 20 83 B9 90 00 00 00 00 8B FA 48 8B D9 74 61", (void*)h_play_frame, (void**)&o_play_frame},
    {"StopAtLabel", {0xEE6900, 0xEE8E40}, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 48 89 74 24", (void*)h_stop_at_label, (void**)&o_stop_at_label},
    {"StopAtFrame", {0xEE69C0, 0xEE8F00}, "48 89 5C 24 10 57 48 83 EC 20 83 B9 90 00 00 00 00 8B FA 48 8B D9 74 61", (void*)h_stop_at_frame, (void**)&o_stop_at_frame},
    {"SetText", {0xEE7DB0, 0xEEA2F0}, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 48 89 74 24", (void*)h_set_text, (void**)&o_set_text},
    {"SetHtmlText", {0xEE7FD0, 0xEEA510}, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 48 89 74 24", (void*)h_set_html_text, (void**)&o_set_html_text},
    {"SetTextFlag", {0xEE90F0, 0xEEB630}, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 48 89 74 24", (void*)h_set_text_flag, (void**)&o_set_text_flag},
    {"Invoke", {0xEE6A70, 0xEE8FB0}, "40 56 57 41 56 48 83 EC 50 48 C7 44 24 40 FE FF FF FF 48 89 5C 24 78 48", (void*)h_invoke, (void**)&o_invoke},
    {"InvokeArgs", {0xEE7300, 0xEE9840}, "48 8B C4 55 57 41 54 41 56 41 57 48 8D A8 28 FF FF FF 48 81 EC B0 01 00", (void*)h_invoke_args, (void**)&o_invoke_args},
    {"SetVisible", {0xEE85B0, 0xEEAAF0}, "48 89 5C 24 10 57 48 83 EC 20 83 B9 90 00 00 00 00 8B FA 48 8B D9 74 61", (void*)h_set_visible, (void**)&o_set_visible},
    {"SetImage", {0xEE8120, 0xEEA660}, "48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 8B F9 E8", (void*)h_set_image, (void**)&o_set_image, true},
    {"LoadMovie", {0xDA4750, 0xDA7970}, "40 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 F9 48 81 EC C0 00 00 00", (void*)h_load_movie, (void**)&o_load_movie},
    {"DestroyMovie", {0xDA1780, 0xDA49A0}, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 48 89 6C 24", (void*)h_destroy_movie, (void**)&o_destroy_movie},
    {"ReplaceTokens", {0xBCF0E0, 0xBD21B0}, "48 89 54 24 10 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8B EC", (void*)h_replace_tokens, (void**)&o_replace_tokens, true},
    {"LoadingText", {0xB54410, 0xB572D0}, "4C 8B DC 57 48 83 EC 70 49 C7 43 A8 FE FF FF FF 49 89 5B 10 49 89 6B 18", (void*)h_loading_text, (void**)&o_loading_text, true},
    {"ChapterTitle", {0xB65A50, 0xB68910}, "48 85 C9 0F 84 C2 02 00 00 48 8B C4 55 41 56 41 57 48 8D 68 A9 48 81 EC", (void*)h_chapter_title, (void**)&o_chapter_title, true},
    {"StoryWait", {0xB68BB0, 0xB6BA70}, "48 83 EC 78 48 C7 44 24 20 FE FF FF FF 83 3D", (void*)h_story_wait, (void**)&o_story_wait, true},
    {"TitleCard", {0xB66B50, 0xB69A10}, "48 85 C9 0F 84 74 05 00 00 48 8B C4 48 89 50 10 55 41 54 41 55 41 56 41", (void*)h_title_card, (void**)&o_title_card, true},
    {"Contact", {0x499A50, 0x49BF70}, "48 8B C4 53 56 57 41 56 41 57 48 81 EC A0 00 00 00 0F 29 70 C8 48 8B F9", (void*)h_contact, (void**)&o_contact, true},
    {"TextEntry", {0x5CAB50, 0x5CD6D0}, "40 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 20 FD FF FF 48 81 EC E0", (void*)h_text_entry, (void**)&o_text_entry, true},
    {"XInputButtons", {0xD9BFC0, 0xD9F1E0}, "40 53 48 83 EC 40 48 8B 05", (void*)h_xinput_buttons, (void**)&o_xinput_buttons, true},
    {"DirectButtons", {0x370320, 0x372CB0}, "40 57 48 83 EC 20 83 79 10 02 48 8B F9 75 08 33 C0 48 83 C4 20 5F C3", (void*)h_direct_buttons, (void**)&o_direct_buttons, true},
    {"KryptPlayer", {0x9BF520, 0x9C2530}, "48 8B C4 55 56 41 57 48 8D 68 D8 48 81 EC 10 01 00 00 80 3D", (void*)h_krypt_player, (void**)&o_krypt_player, true},
    // Only called, not hooked: no detour.
    {"KryptRay", {0x99CC20, 0x99FC30}, "48 8B C4 57 48 81 EC 20 04 00 00 48 C7 44 24 20 FE FF FF FF 48 89 58 08", nullptr, nullptr, true},
    {"WindowProc", {0x1539B80, 0x1518690}, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83", (void*)h_window_proc, (void**)&o_window_proc, true},
};

bool bytes_match(uintptr_t address, const char* pattern) {
    for (const char* p = pattern; *p; ++address) {
        unsigned expected = 0;
        uint8_t actual = 0;
        if (!read_bytes(address, &actual, 1) || std::sscanf(p, "%2x", &expected) != 1 || expected != actual) return false;
        p += p[2] ? 3 : 2;
    }
    return true;
}

bool known_build() {
    const uintptr_t base = game_slide();
    uint32_t header = 0, time = 0, size = 0;
    if (!read_bytes(base + 0x3C, &header, 4) || !read_bytes(base + header + 8, &time, 4) || !read_bytes(base + header + 0x50, &size, 4)) return false;
    for (const Build& known : kBuilds) if (time == known.link_time && size == known.image_size) g_build = &known;
    log_write("MK11 Access %s", MKA_VERSION);
    log_write("game: link time %08x, size %08x, %s", (unsigned)time, (unsigned)size, g_build ? g_build->name : "not known");
    return g_build;
}

// States whenever they change, and positions every few seconds: the evidence
// for what the static analysis could not show.
void log_fight(uint32_t now) {
    static uint32_t flags = 0, round = 0, last = 0;
    static bool present = false;
    const bool changed = g_fight.present() != present || g_fight.round != round || (g_fight.flags & 4) != flags;
    if (!changed && !(g_fight.fighter[1] && now - last > 3000)) return;
    present = g_fight.present();
    flags = g_fight.flags & 4;
    round = g_fight.round;
    last = now;
    log_write("fight %s", describe(g_fight).c_str());
}

DWORD WINAPI tick_thread(void*) {
    for (;;) {
        Sleep(15);
        std::lock_guard lock(g_mutex);
        const uint32_t now = GetTickCount();
        g_fight = read_fight();
        find_my_side();
        log_fight(now);
        tick_pads(now);
        g_reader.set_health(g_fight.health[0], g_fight.health[1]);
        // Not the benchmark (round -1).
        const bool running = g_fight.present() && g_fight.round != 0xFFFFFFFF && (g_fight.flags & 4);
        static bool was_fighting = false;
        g_reader.set_round(running, g_fight.view.x[0], g_fight.view.x[1], now);
        if (was_fighting != g_reader.is_fighting()) { was_fighting = !was_fighting; log_write("fight sounds %s", was_fighting ? "on" : "off"); }
        // Not in the fights behind the title screen, the benchmark (round -1), the entrances and after the last hit (flag 4 is off).
        if (!g_reader.is_fighting() || g_fight.round == 0xFFFFFFFF || !(g_fight.flags & 4)) g_fight.view.live = false;
        static bool was_paused = false, was_scene = false;
        static uint32_t menus = 0;
        if (menus != g_reader.menus_over_fight() || !g_in_front) g_cues.pause(now);
        menus = g_reader.menus_over_fight();
        g_cues.update(g_fight.view, now);
        const bool quiet = (g_fight.view.scene && !was_scene) || (g_cues.paused() && !was_paused);
        was_scene = g_fight.view.scene;
        was_paused = g_cues.paused();
        if (quiet) audio::stop();
        g_reader.tick(now);
        krypt::tick(now, g_menu_open || !g_in_front);
    }
}

}  // namespace

bool install(const std::wstring& settings_file) {
    g_settings_file = settings_file;
    crash_log::start(settings_file.substr(0, settings_file.find_last_of(L"\\/")) + L"\\mk11-access.crash.txt");
    std::vector<MenuRow> rows = settings_rows();
    for (MenuRow& row : rows)
        if (!is_listen_row(row)) row.value = valid_value(row, GetPrivateProfileIntW(row.section.c_str(), row.key.c_str(), row.standard, settings_file.c_str()));
    g_menu.load(rows);
    apply_options();
    g_reader.set_stop([] { if (!g_menu_open) speech::stop(); });
    g_reader.set_position_source([] { return g_cues.position(); });

    if (!known_build()) { log_write("hooks: unknown game build; nothing was hooked"); return false; }
    const uintptr_t base = game_slide();
    for (const Site& site : kSites)
        if (!site.optional && !bytes_match(base + site.here(), site.bytes)) { log_write("hooks: %s does not match; nothing was hooked", site.name); return false; }
    if (MH_Initialize() != MH_OK) return false;
    unsigned count = 0;
    for (const Site& site : kSites) {
        const bool match = bytes_match(base + site.here(), site.bytes);
        if (!site.detour) { g_ray_checked = match; if (!match) log_write("hooks: %s differs, not used", site.name); continue; }
        const MH_STATUS status = match ? MH_CreateHook(reinterpret_cast<void*>(base + site.here()), site.detour, site.original) : MH_ERROR_UNSUPPORTED_FUNCTION;
        if (status == MH_OK) { ++count; continue; }
        log_write("hooks: %s left out: %s", site.name, MH_StatusToString(status));
        if (site.optional) continue;
        MH_Uninitialize();
        return false;
    }
    const MH_STATUS status = MH_EnableHook(MH_ALL_HOOKS);
    log_write("hooks: %u sites, %s", count, MH_StatusToString(status));
    if (status != MH_OK) { MH_Uninitialize(); return false; }
    krypt::start(settings_file.substr(0, settings_file.find_last_of(L"\\/")));
    CloseHandle(CreateThread(nullptr, 0, tick_thread, nullptr, 0, nullptr));
    return true;
}

}  // namespace hooks
}  // namespace mka
