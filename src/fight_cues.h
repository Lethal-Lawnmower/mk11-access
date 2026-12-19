// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <functional>
#include <string>

// Decides which sounds and words describe where the fighters stand and how
// attacks land. Has no Windows or game dependencies, so it can be tested alone.
namespace mka {

// One look at the fight. x runs along the arena from the left end of the
// screen to the right end; `left` and `right` are the limits for the fighters.
struct FightView {
    bool live = false;  // a round is being played and everything below was readable
    float x[2] = {}, height[2] = {};
    float left = 0, right = 0;
    bool scene = false;  // win pose and the like: the positions mean nothing to the player
};

enum class AttackKind { High, Mid, Low, Overhead, Throw, Unblockable, Unknown };
// The game's own numbering; see "Attack kind" in docs/engine-findings.md.
AttackKind attack_kind(uint32_t game_kind);

enum class Cue { Distance, SideSwitch, OwnWall, OtherWall, High, Mid, Low, Overhead, Throw, Unblockable, ArenaObject };

class FightCues {
public:
    struct Options {
        int player = 1;          // 1 left, 2 right at the start of a match
        // Volumes in percent, 0 is off.
        int distance = 0, side_switch = 60, hit_height = 60, wall = 60;
        bool only_hits_on_you = true;
        bool say_side = false;   // "Opponent left" in words when you change sides
    };
    // pan: -1 left to 1 right. volume: 0 to 1. pitch: 1 is the cue's own.
    using Play = std::function<void(Cue cue, float pan, float volume, float pitch)>;
    using Say = std::function<void(const std::wstring& text)>;
    explicit FightCues(Play play, Say say = {}) : play_(std::move(play)), say_(std::move(say)) {}
    void set_options(const Options& options) { options_ = options; }

    void update(const FightView& view, uint32_t now);
    // A menu opened over the fight: silence at once, until the fighters have
    // stood still and then move or hit again. The game does not tell when it closes.
    void pause(uint32_t now);
    bool paused() const { return pause_ != Pause::None; }
    // victim: 0 or 1, the player who was touched.
    void contact(int victim, AttackKind kind, bool blocked, uint32_t now);
    // "Opponent right, close. Your back is to the wall", empty when unknown.
    std::wstring position() const;

private:
    int me() const { return options_.player == 2 ? 1 : 0; }
    void walls(int player, Cue cue);

    enum class Pause { None, Starting, Frozen };

    Play play_;
    Say say_;
    Pause pause_ = Pause::None;
    uint32_t pause_since_ = 0;
    Options options_;
    FightView view_;
    int side_ = 0;                 // where the opponent is: -1 left, 1 right, 0 not known yet
    int new_side_ = 0;
    uint32_t new_side_since_ = 0;
    bool at_wall_[2] = {};
    uint32_t last_tick_ = 0, last_move_ = 0;
    uint32_t last_contact_[2] = {};
    AttackKind last_kind_[2] = {AttackKind::Unknown, AttackKind::Unknown};
};

}
