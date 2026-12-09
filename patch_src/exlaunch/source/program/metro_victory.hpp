#pragma once
#include <cstdint>

namespace ocoop::metro {
// Only the mapped Mofumofu victory entry can arm this guard. The subsequent
// Main Shine and City states are observations, never triggers for progression.
enum class Phase : unsigned { Idle, Victory, MainMoon, WipeClose, WipeWait, CityEnd, StageRequested };
struct Victory {
    static constexpr unsigned WarningTicks = 1800;
    static constexpr unsigned FinalWarningTicks = 7200;
    unsigned generation = 0, ticks = 0;
    Phase phase = Phase::Idle;
    std::uintptr_t boss = 0; // identity only; never dereferenced
    constexpr bool Active(unsigned gen, bool coop) const {
        return coop && phase != Phase::Idle && generation == gen;
    }
    constexpr void Reset() { *this = {}; }
    constexpr bool Begin(unsigned gen, bool coop, std::uintptr_t identity) {
        if (!coop || !identity || Active(gen, coop)) return false;
        Reset(); generation = gen; boss = identity; phase = Phase::Victory;
        return true;
    }
    constexpr bool Observe(unsigned gen, bool coop, Phase next) {
        if (!Active(gen, coop) || next <= phase) return false;
        phase = next; ticks = 0; return true;
    }
    // Ticks come from the sequence's native PlayStage, not both player
    // controls. Never advance a nerve or manufacture a save when stalled.
    constexpr bool Tick(unsigned gen, bool coop) {
        if (!Active(gen, coop) || ticks == FinalWarningTicks) return false;
        ++ticks;
        return ticks == WarningTicks || ticks == FinalWarningTicks;
    }
};
constexpr bool CheckPolicy() {
    Victory v{};
    if (v.Begin(1, false, 1) || v.Begin(1, true, 0) ||
        v.Observe(1, true, Phase::CityEnd) || !v.Begin(1, true, 42)) return false;
    if (v.Begin(1, true, 42) || !v.Active(1, true) || v.Active(2, true) ||
        v.Active(1, false) || !v.Observe(1, true, Phase::MainMoon) ||
        v.Observe(1, true, Phase::Victory)) return false;
    v.Reset();
    return !v.Active(1, true);
}
static_assert(CheckPolicy());
}
