// SPDX-License-Identifier: GPL-3.0-only
#include "fight_cues.h"

#include <algorithm>
#include <cmath>

namespace mka {
namespace {

// Distances are in the game's units. These were measured in Injustice 2 (a round opens 250 apart; attacks touched
// at 54 to 195). Not measured in Mortal Kombat 11 yet: the log of the first fights has to confirm them.
constexpr float kOpening = 250;
constexpr float kVeryClose = 120, kClose = 200, kMiddle = 400;
constexpr float kWallNear = 100, kWallLeft = 200;  // reaching the wall, leaving it again
constexpr float kSideMargin = 10;
constexpr uint32_t kSideSettleMs = 60;      // a jump over the opponent, not a brush past
constexpr uint32_t kSameContactMs = 90;     // the game asks several times per contact
constexpr uint32_t kStillMs = 5000;         // no distance sound while nobody moves
constexpr uint32_t kFastestMs = 150, kSlowestMs = 1500;
constexpr uint32_t kFrozenMs = 150;         // this long without movement: the pause has begun
constexpr uint32_t kNeverFrozenMs = 3000;   // a menu over a fight that goes on, as online

float gap_behind(const FightView& view, int player) {
    const bool on_left = view.x[player] < view.x[1 - player];
    return on_left ? view.x[player] - view.left : view.right - view.x[player];
}

}  // namespace

AttackKind attack_kind(uint32_t game_kind) {
    switch (game_kind) {
        case 0: case 1: return AttackKind::High;
        case 2: case 7: case 8: return AttackKind::Mid;
        case 3: case 5: case 6: return AttackKind::Low;
        case 4: return AttackKind::Overhead;
        default: return game_kind >= 9 && game_kind <= 14 ? AttackKind::Unblockable : game_kind >= 15 && game_kind <= 24 ? AttackKind::Throw : AttackKind::Unknown;
    }
}

void FightCues::walls(int player, Cue cue) {
    const float gap = gap_behind(view_, player);
    if (!at_wall_[player] && gap < kWallNear) {
        at_wall_[player] = true;
        if (options_.wall) play_(cue, view_.x[player] < view_.x[1 - player] ? -0.8f : 0.8f, options_.wall / 100.0f, 1);
    } else if (gap > kWallLeft) {
        at_wall_[player] = false;
    }
}

void FightCues::update(const FightView& view, uint32_t now) {
    if (!view.live) {
        pause_ = Pause::None;
        view_ = view;
        side_ = new_side_ = 0;
        at_wall_[0] = at_wall_[1] = false;
        return;
    }
    const bool started = !view_.live;
    const auto differs = [](const float (&a)[2], const float (&b)[2]) { return std::fabs(a[0] - b[0]) > 0.1f || std::fabs(a[1] - b[1]) > 0.1f; };
    const bool moved = started || differs(view.x, view_.x) || differs(view.height, view_.height);
    if (moved) last_move_ = now;
    view_ = view;
    if (pause_ == Pause::Starting) {
        // Both counts begin when the menu opens.
        const uint32_t still_since = static_cast<int32_t>(last_move_ - pause_since_) > 0 ? last_move_ : pause_since_;
        if (now - still_since >= kFrozenMs) pause_ = Pause::Frozen;
        else if (now - pause_since_ >= kNeverFrozenMs) pause_ = Pause::None;
    } else if (pause_ == Pause::Frozen && moved) {
        pause_ = Pause::None;
    }
    if (pause_ != Pause::None) return;
    // The side from before the scene is kept, so a change is heard after it.
    if (view.scene) { new_side_ = 0; return; }

    const float offset = view.x[1 - me()] - view.x[me()];
    const int side = offset > kSideMargin ? 1 : offset < -kSideMargin ? -1 : 0;
    if (side_ == 0) side_ = side;
    if (side == 0 || side == side_) {
        new_side_ = 0;
    } else if (new_side_ != side) {
        new_side_ = side;
        new_side_since_ = now;
    } else if (now - new_side_since_ >= kSideSettleMs) {
        side_ = side;
        new_side_ = 0;
        // Behind another fighter is another wall.
        at_wall_[0] = at_wall_[1] = false;
        if (options_.side_switch) play_(Cue::SideSwitch, side * 0.8f, options_.side_switch / 100.0f, 1);
        if (options_.say_side && say_) say_(side < 0 ? L"Opponent left" : L"Opponent right");
    }
    if (side_ == 0 || new_side_) return;

    walls(me(), Cue::OwnWall);
    walls(1 - me(), Cue::OtherWall);

    if (!options_.distance || now - last_move_ > kStillMs) return;
    // Twice the opening distance and more is the slowest.
    const float far = std::clamp(std::fabs(offset) / (2 * kOpening), 0.0f, 1.0f);
    if (now - last_tick_ < kFastestMs + static_cast<uint32_t>(far * (kSlowestMs - kFastestMs))) return;
    last_tick_ = now;
    play_(Cue::Distance, side_ * 0.8f, options_.distance / 100.0f, 1);
}

void FightCues::contact(int victim, AttackKind kind, bool blocked, uint32_t now) {
    if (victim < 0 || victim > 1 || kind == AttackKind::Unknown || !view_.live) return;
    // Nothing can be hit in a stopped fight, so it goes on.
    if (pause_ == Pause::Frozen) pause_ = Pause::None;
    if (paused() || view_.scene) return;
    const bool repeated = last_kind_[victim] == kind && now - last_contact_[victim] < kSameContactMs;
    last_kind_[victim] = kind;
    last_contact_[victim] = now;
    if (repeated || !options_.hit_height || (options_.only_hits_on_you && victim != me())) return;
    static constexpr Cue kCues[] = {Cue::High, Cue::Mid, Cue::Low, Cue::Overhead, Cue::Throw, Cue::Unblockable};
    const float pan = view_.x[victim] < view_.x[1 - victim] ? -0.5f : 0.5f;
    play_(kCues[static_cast<int>(kind)], pan, options_.hit_height / 100.0f * (blocked ? 0.5f : 1.0f), 1);
}

void FightCues::pause(uint32_t now) {
    if (!view_.live) return;
    pause_ = Pause::Starting;
    pause_since_ = now;
}

std::wstring FightCues::position() const {
    if (!view_.live || view_.scene) return {};
    const float offset = view_.x[1 - me()] - view_.x[me()], distance = std::fabs(offset);
    std::wstring line = offset < 0 ? L"Opponent left, " : L"Opponent right, ";
    line += distance < kVeryClose ? L"very close" : distance < kClose ? L"close" : distance < kMiddle ? L"middle distance" : L"far";
    if (gap_behind(view_, me()) < kWallNear) line += L". Your back is to the wall";
    if (gap_behind(view_, 1 - me()) < kWallNear) line += L". Opponent's back is to the wall";
    return line;
}

}  // namespace mka
