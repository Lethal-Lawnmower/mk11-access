// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "paged_document.h"
#include "speech_options.h"

// Turns what Mortal Kombat 11 does to its Scaleform movies (texts set, frame labels
// played) into announcements. No Windows or game code, so it can be tested alone.
//
// Nearly every screen works the same way: a clip plays "GainFocus" and the texts
// inside it are the item. The reader follows that rule; screens.cpp lists what
// does not.
namespace mka {

class Reader {
public:
    using Say = std::function<void(const std::wstring& text, bool interrupt)>;
    using Options = SpeechOptions;
    explicit Reader(Say say) : sink_(std::move(say)) {}
    void set_options(const Options& options) { options_ = options; }
    const Options& options() const { return options_; }
    // known: it is certain which fighter is the player's; online: the other one is moved by somebody else.
    void set_sides(bool known, bool online) { side_known_ = known; online_ = online; }

    void movie_opened(uintptr_t movie, const std::string& name);
    void movie_closed(uintptr_t movie);
    // `name` is the movie's name, for movies that were open before the first event.
    void text_set(uintptr_t movie, const std::string& name, const std::string& path, const std::wstring& text, uint32_t now);
    void label_played(uintptr_t movie, const std::string& name, const std::string& clip, const std::string& label, uint32_t now);
    // Any other ActionScript function; most only move things.
    void function_called(uintptr_t movie, const std::string& name, const std::string& path, const std::string& argument, uint32_t now);
    void visible_set(uintptr_t movie, const std::string& name, const std::string& clip, bool visible);
    // The picture a clip gets, by the name of its file.
    void image_set(uintptr_t movie, const std::string& name, const std::string& clip, const std::string& image);
    // What the game replaced a button token by: "!1Confirm" by "A" or "vk0D_INT".
    void token_learned(const std::wstring& token, const std::wstring& shown) { tokens_[token] = shown; }
    void tick(uint32_t now);

    // A short press reads the state of the fight, or repeats the last speech elsewhere; holding it always repeats.
    void speech_button(bool down, uint32_t now);
    // Everything readable on the screen that had the focus last.
    void read_screen();
    // Tutorials only: goes through the instruction piece by piece, or reads all of it. False: no tutorial is open.
    enum class LessonMove { Previous, Next, All };
    bool lesson_command(LessonMove move);
    void cancel_speech_button() { button_used_ = true; }
    void set_position_source(std::function<std::wstring()> source) { position_ = std::move(source); }
    // Health from the game's memory: part of a full bar, below 0 when unknown.
    void set_health(float player1, float player2) { health_[0] = player1; health_[1] = player2; }
    // From the game's memory, at every tick: whether a round runs, and where both fighters stand.
    void set_round(bool running, float x1, float x2, uint32_t now);
    // Silences the speech at once.
    void set_stop(std::function<void()> stop) { stop_ = std::move(stop); }
    // "560 Time Krystals. Last seen: 12,000 Koins": what the screen shows, then what it showed before. Empty when nothing was seen yet.
    std::wstring currency() const;

    bool is_fighting() const { return fighting_ && !demo_; }
    bool demo() const { return demo_; }  // the fights behind the title screen
    uint32_t menus_over_fight() const { return menus_over_fight_; }
    void set_button_hints(bool wanted) { button_hints_ = wanted; }
    void set_timer_calls(bool wanted) { timer_calls_ = wanted; }
    void set_single_hits(bool wanted) { single_hits_ = wanted; }
    // A hit landed on `victim` (0 left, 1 right); `damage` is the part of a full bar it took.
    void contact(int victim, float damage, bool blocked, uint32_t now);
    void set_typing(bool typing) { typing_ = typing; }  // the game's own box for a name is open

private:
    struct Text { std::wstring value; uint32_t order = 0; };
    struct Due { uint32_t since = 0, last = 0; };
    struct Combo { std::wstring hits, damage; uint32_t last = 0; int attacker = -1; bool open = false; };  // attacker: -1 unknown
    struct Movie {
        std::string name;
        std::map<std::string, Text> texts;
        std::map<std::string, std::string> labels;   // last frame label of each clip, in small letters
        std::set<std::string> invisible;
        std::map<std::string, std::string> images;   // the picture of each clip, see image_set
        std::map<std::string, std::pair<float, float>> bars;  // Kombat Kard: the scroll bar of each list
        std::vector<std::string> focus;              // clips that have the focus: a page tab and a row, for example
        std::map<size_t, Due> due;                   // text groups waiting to be spoken
        std::map<std::string, std::wstring> spoken;  // group fields: what was last spoken
        std::wstring title;                          // last title spoken
        Combo combo[2];
        std::pair<float, float> scroll = {0, 0};     // the part of a long list that is on the screen, in percent
        uint32_t refilled = 0;                       // main menu: its cards got other names
        std::set<std::wstring> hints;                // what buttons do and other hints, each said once
        std::map<std::string, std::wstring> settings;  // practice options as last known, see other_settings
        int first_side = 0;                          // fighter select: the side this player chose on first
        bool fatal_blow[2] = {};                     // health display: it can be used now
        int side = 0;                                // meter display: whose it is
        bool timer_matters = false;                  // a short limit: the timer calls are made
        uint32_t list_opened = 0;                    // towers: the rewards were opened with a button
        int timer_start = -1, timer_last = -1;       // fight HUD: the round timer's first and last value
        std::set<int> timer_said;                    // the calls of this round said already
    };
    struct Pending { bool active = false, value = false; uintptr_t movie = 0; uint32_t since = 0, last = 0; std::vector<std::string> clips; std::string path; };

    Movie& movie(uintptr_t id, const std::string& name);
    // Clips around `within` are taken as visible: the cursor is in there.
    bool is_shown(const Movie& movie, const std::string& path, const std::string& within = {}) const;
    std::string item_of(const Movie& movie, const std::string& clip) const;
    std::string button_line(const Movie& m) const;  // where the page has it, empty without one; button_line.cpp
    std::wstring button_hints(Movie& m);
    std::wstring panel_text(const Movie& m, const std::string& path) const;
    void add_details(uintptr_t id, Movie& m, std::vector<std::wstring>& parts, size_t place, uint32_t now);
    int collect_side_ = 0;  // only the lines of this side of the screen; 0: all
    std::vector<std::wstring>* collect_ = nullptr;  // while set, say() puts its lines here instead of speaking them
    std::vector<std::wstring> texts_under(const Movie& movie, const std::string& clip) const;
    std::vector<std::wstring> states_of(const Movie& movie, const std::string& clip) const;
    // Texts that belong to the item but stand elsewhere on the screen. `before`: spoken ahead of its own texts.
    std::vector<std::wstring> companions_of(const Movie& movie, const std::string& item, bool before) const;
    // Fighter select and the Kombat Kard, kard.cpp.
    std::vector<std::wstring> fighter_states(const Movie& m, int side) const;
    void learn_fighters(const Movie& m);
    std::wstring fighter_in(const Movie& m, const std::string& clip) const;
    std::vector<std::wstring> kard_item(const Movie& m, const std::string& item) const;
    std::wstring kard_position(const Movie& m, const std::string& item) const;
    // The Kustomize pages of a fighter, gear.cpp.
    std::string gear_slot_beside(const Movie& m, const std::string& item) const;
    std::vector<std::wstring> gear_item(const Movie& m, const std::string& item) const;
    std::vector<std::wstring> gear_prompts(Movie& m, const std::string& item);
    bool is_preset(const Movie& m, const std::string& path) const;
    std::wstring binding(const Movie& m, const std::string& item) const;
    std::wstring bindings(const Movie& m, const std::string& clip) const;
    std::vector<std::wstring> binding_item(Movie& m, const std::string& item);
    bool binding_text(uintptr_t id, Movie& m, const std::string& path, uint32_t now);
    void tick_bindings(uintptr_t id, Movie& m, uint32_t now);
    std::wstring opened_by(const Movie& m, const std::string& path) const;
    std::wstring gear_page() const;  // "AI BEHAVIOR, 4 of 4"
    std::wstring fighter_summary(const std::wstring& fighter);
    // currency.cpp
    std::vector<std::pair<std::wstring, std::wstring>> wallet_amounts(const Movie& m, const std::string& path) const;
    void learn_wallet(const Movie& m, const std::string& path);
    std::wstring own_rank(const Movie& m) const;
    std::wstring team_results(const Movie& m, int side) const;
    void mark_fact(Movie& m, const std::string& clip, uint32_t now);
    void gear_opened(uintptr_t id, Movie& m, const std::string& clip, const std::string& label, uint32_t now);
    std::wstring menu_header() const;  // of the page of the main menu that is open
    std::vector<std::wstring> leaderboard_row(const Movie& movie, const std::string& row) const;
    std::vector<std::wstring> result_table(const Movie& movie, int player) const;
    std::wstring position_of(const Movie& movie, const std::string& item) const;
    void focus_changed(uintptr_t id, Movie& movie, const std::string& clip, bool gained, uint32_t now);
    void announce(Movie& movie, uint32_t now, bool interrupt = true);
    void mark_groups(Movie& movie, const std::string& path, bool whole_clip, uint32_t now);
    void tick_groups(uintptr_t id, Movie& movie, uint32_t now);
    void fight_text(Movie& movie, const std::string& path, const std::wstring& value, uint32_t now);
    void round_timer(Movie& movie, const std::string& path, const std::wstring& value);
    void fight_label(Movie& movie, const std::string& clip, const std::string& label, uint32_t now);
    void tick_fight(Movie& movie, uint32_t now);
    void say_combo(Combo& combo);
    std::wstring fight_status() const;
    int meter_bars(int player, bool offensive) const;
    std::wstring field(const Movie& movie, const char* fragment) const;
    void say(const std::wstring& text, bool interrupt);
    std::wstring spoken_tokens(const std::wstring& raw) const;
    // lessons.cpp
    void lesson_label(Movie& movie, const std::string& clip, const std::string& label, bool changed, uint32_t now);
    void lesson_text(Movie& movie, const std::string& path, const std::wstring& value, uint32_t now);
    void tick_lesson(Movie& movie, uint32_t now);
    std::vector<std::wstring> lesson_steps(const Movie& movie) const;
    std::vector<std::wstring> lesson_parts() const;
    std::wstring lesson_now() const;
    bool lesson_uses_select() const;
    bool in_lesson() const;
    // practice.cpp
    void practice_label(Movie& movie, const std::string& clip, const std::string& label, uint32_t now);
    std::wstring other_settings(Movie& m, const std::string& changed);
    void practice_hit(const Movie& movie, const std::string& path, const std::wstring& value, uint32_t now);
    void practice_text(const Movie& movie, const std::string& path, uint32_t now);
    void tick_practice(const Movie& movie, uint32_t now);
    std::wstring frame_data(const Movie& movie) const;
    // move_list.cpp
    std::vector<std::wstring> move_context(Movie& movie, const std::string& item);
    void tick_moves(const Movie& movie, uint32_t now);
    void moves_closed(uint32_t now);
    std::vector<std::wstring> tagged_moves() const;
    // document.cpp
    void document_text(const Movie& movie, const std::string& path, const std::wstring& raw, uint32_t now);
    void document_label(const Movie& movie, const std::string& clip, const std::string& label, bool changed, uint32_t now);
    bool document_scrolled(const Movie& movie, const std::string& method, uint32_t now);
    void tick_document(const Movie& movie, uint32_t now);
    bool read_document();
    void repeat();
    int me() const { return options_.player - 1; }

    Say sink_;
    Options options_;
    std::map<uintptr_t, Movie> movies_;
    std::map<std::wstring, std::wstring> tokens_;
    std::map<std::string, std::wstring> fighters_;  // names by picture
    std::wstring options_page(const Movie& page) const;
    std::wstring options_page_;
    std::wstring augments_said_;
    std::map<std::wstring, std::wstring> wallet_;   // the last amount of each currency
    Pending pending_;
    uintptr_t last_focus_movie_ = 0;
    int last_cursor_side_ = 0;
    bool side_known_ = false, online_ = false;
    static constexpr int kLessonSteps = 5;
    struct { uint32_t steps_due = 0; std::wstring steps_said, result_text; int result = -1;
             uint32_t hint_due = 0; bool hinted = false; int place = -1; size_t places = 0; std::wstring first; } lesson_;
    PagedDocument document_;
    uint32_t document_due_ = 0;
    struct { uint32_t recorder_due = 0, frames_due = 0; bool recording = false; } practice_;
    bool moves_due_ = false, typing_ = false;
    std::vector<std::string> last_clips_;  // what was last said to have the cursor
    std::wstring move_heading_;
    uint32_t box_closed_ = 0;
    std::wstring rewards(const Movie& m, int player) const;
    uint32_t order_ = 0, item_spoken_ = 0;
    uint32_t rewards_said_ = 0;     // the line KONTINUE follows them after half a second and waits for them
    std::wstring last_group_;       // two copies of one movie say the same at the same moment
    uint32_t last_group_time_ = 0;
    bool button_hints_ = true;
    struct { uintptr_t movie = 0; uint32_t last = 0; std::vector<std::string> items; } rebound_;  // actions that just got another button
    struct LastContact { int victim = -1; bool blocked = false; uint32_t time = 0; } last_contact_;  // the attack level in practice comes in the same tick
    bool timer_calls_ = true;  // round timer: half time, 10, 5, 3, 2, 1
    bool single_hits_ = false;  // the damage of a hit that is not part of a combo
    struct LoneHit { uint32_t since = 0, last = 0; int hits = 0; float damage = 0; };
    LoneHit lone_hit_[2];  // by victim
    std::vector<std::wstring> item_parts_;  // what was last said of the item under the cursor
    std::vector<std::wstring> history_;  // the last interrupting speech and what followed it
    std::function<std::wstring()> position_;
    float health_[2] = {-1, -1};
    int quarter_[2] = {4, 4};
    uint32_t quarter_since_[2] = {};
    bool demo_ = false, fighting_ = false;
    bool title_ = false;            // the title screen came last, no menu since: a fight that starts now is its demonstration
    bool pause_menu_ = false;       // the pause menu is on the screen
    uint32_t menu_over_since_ = 0;  // when another menu came up over the fight; 0: none
    float round_x_[2] = {};
    std::function<void()> stop_;
    void menu_over_fight(uint32_t now);
    void pause_menu(bool shown, uint32_t now);
    struct { uintptr_t movie = 0; uint32_t since = 0; int row = 0; } history_edge_;  // the line that scrolled in
    uint32_t finish_due_ = 0, bars_due_ = 0;
    bool finish_her_ = false;
    int offensive_said_ = -1, defensive_said_ = -1;
    uint32_t menus_over_fight_ = 0;
    bool button_down_ = false, button_used_ = false;
    uint32_t button_since_ = 0;
};

bool is_focus_label(const std::string& label);
bool is_unfocus_label(const std::string& label);

}
