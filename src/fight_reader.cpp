// SPDX-License-Identifier: GPL-3.0-only
#include "fight_reader.h"

#include <cmath>
#include <cstdio>

#include "build.h"
#include "memory.h"

namespace mka {
namespace {

constexpr uintptr_t kFlags = 8, kTeams = 0x768, kRoundState = 0x798;
constexpr uintptr_t kTeamActive = 0, kTeamMembers = 8, kTeamCount = 0x10;
constexpr uintptr_t kInfoFighter = 0x20, kInfoIndex = 0x28, kInfoSerial = 0x2C, kInfoPad = 0x30, kInfoMeter = 0x3D8;
constexpr uint32_t kSerialCount = 0x1770, kMaxMembers = 8;
constexpr uintptr_t kFighterActor = 0x20, kFighterInfo = 0x950, kFighterHealth = 0xC20, kFighterFullHealth = 0xC24, kActorLocation = 0x118;
constexpr uintptr_t kPadSize = 0xF10, kPadLink = 0x10, kPadFlags = 0x18;
constexpr uint32_t kPadCount = 12, kRealPads = 8, kPadOff = 0x400;

uint32_t read_u32(uintptr_t address, uint32_t failed) {
    uint32_t value = 0;
    return read_bytes(address, &value, sizeof value) ? value : failed;
}

// A side can have several fighters (tag, group battles); this is the one who fights now.
uintptr_t active_player(uintptr_t game, int side) {
    const uintptr_t team = read_pointer(game + kTeams + 8 * side), members = team ? read_pointer(team + kTeamMembers) : 0;
    const uint32_t active = team ? read_u32(team + kTeamActive, kMaxMembers) : kMaxMembers, count = team ? read_u32(team + kTeamCount, 0) : 0;
    return members && active < count && count <= kMaxMembers ? read_pointer(members + 8 * active) : 0;
}

}  // namespace

Sides read_sides() {
    Sides out;
    if (!build()) return out;
    const uintptr_t slide = game_slide(), game = read_pointer(slide + build()->game);
    for (int i = 0; game && i < 2; ++i) {
        const uintptr_t info = active_player(game, i), pad = info ? read_pointer(info + kInfoPad) : 0;
        const uint32_t slot = pad ? read_u32(pad, kPadCount) : kPadCount;
        if (slot >= kPadCount) continue;
        out.slot[i] = static_cast<int>(slot);
        const uintptr_t entry = slide + build()->pads + kPadSize * slot;
        if (read_u32(entry + kPadFlags, kPadOff) & kPadOff) continue;
        uint32_t real = read_u32(entry, kPadCount);
        if (real >= kRealPads) {
            const uintptr_t link = read_pointer(entry + kPadLink);
            real = link ? read_u32(link, kPadCount) : kPadCount;
        }
        out.here[i] = real < kRealPads;
    }
    return out;
}

FightRead read_fight() {
    FightRead out;
    if (!build()) return out;
    const uintptr_t slide = game_slide(), game = read_pointer(slide + build()->game);
    if (!game) return out;
    out.flags = read_u32(game + kFlags, 0);
    out.round = read_u32(game + kRoundState, 0);

    uintptr_t fighters[2] = {};
    float health[2] = {-1, -1}, full[2] = {}, meter[2] = {-1, -1};
    for (int i = 0; i < 2; ++i) {
        const uintptr_t info = active_player(game, i), fighter = info ? read_pointer(info + kInfoFighter) : 0;
        const uint32_t index = info ? read_u32(info + kInfoIndex, kSerialCount) : kSerialCount;
        if (!fighter || index >= kSerialCount || read_u32(slide + build()->serials + 4 * index, 0) != read_u32(info + kInfoSerial, 1)) return out;
        if (read_pointer(fighter + kFighterInfo) != info) return out;  // the two point at each other
        fighters[i] = fighter;
        float now = -1, most = 0, value = -1;
        if (read_bytes(fighter + kFighterHealth, &now, 4) && read_bytes(fighter + kFighterFullHealth, &most, 4) && std::isfinite(now) && std::isfinite(most) && most > 0 && now >= 0 &&
            now <= most * 1.001f) {
            health[i] = now / most;
            full[i] = most;
        }
        if (read_bytes(info + kInfoMeter, &value, 4) && std::isfinite(value)) meter[i] = value;
    }
    for (int i = 0; i < 2; ++i) {
        out.fighter[i] = fighters[i];
        out.health[i] = health[i];
        out.full_health[i] = full[i];
        out.meter[i] = meter[i];
    }

    float origin[3], axis[3];
    if (!read_bytes(slide + build()->arena_left_end, origin, sizeof origin) || !read_bytes(slide + build()->arena_axis, axis, sizeof axis) ||
        !read_bytes(slide + build()->left_limit, &out.view.left, 4) || !read_bytes(slide + build()->right_limit, &out.view.right, 4))
        return out;
    const float length = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
    bool ok = std::fabs(length - 1) < 0.01f && out.view.left < out.view.right;
    for (int i = 0; i < 2; ++i) {
        float at[3];
        const uintptr_t actor = read_pointer(out.fighter[i] + kFighterActor);
        if (!actor || !read_bytes(actor + kActorLocation, at, sizeof at)) return out;
        out.view.x[i] = (at[0] - origin[0]) * axis[0] + (at[1] - origin[1]) * axis[1] + (at[2] - origin[2]) * axis[2];
        out.view.height[i] = at[2];
        // A fighter outside the arena is parked or still entering.
        ok = ok && std::isfinite(out.view.x[i]) && out.view.x[i] > out.view.left - 500 && out.view.x[i] < out.view.right + 500;
    }
    out.view.live = ok && out.health[0] > 0 && out.health[1] > 0;
    return out;
}

std::string describe(const FightRead& read) {
    char line[300];
    std::snprintf(line, sizeof line, "fighters %d round %d flags %x live %d x %.0f %.0f height %.0f %.0f limits %.0f %.0f health %.3f %.3f of %.3f %.3f meter %.3f %.3f", read.present(),
                  static_cast<int>(read.round), static_cast<unsigned>(read.flags), read.view.live, read.view.x[0], read.view.x[1], read.view.height[0], read.view.height[1], read.view.left,
                  read.view.right, read.health[0], read.health[1], read.full_health[0], read.full_health[1], read.meter[0], read.meter[1]);
    return line;
}

}  // namespace mka
