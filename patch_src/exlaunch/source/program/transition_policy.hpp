#pragma once

namespace ocoop::transition {
enum class Phase { Idle, Joining, NativeTransit, StageRequested };
enum class Result { None, Joined, GraceExpired, Exit, Timeout, Invalid, SceneReset };
struct Engine {
    static constexpr unsigned GraceTicks = 180;
    static constexpr unsigned TransitTicks = 600;
    Phase phase = Phase::Idle;
    Result last = Result::None;
    unsigned generation = 0, remaining = 0, joinWatchdog = 0;
    int rider = -1;
    bool sawBind = false;
    constexpr bool Active(unsigned gen) const {
        return phase != Phase::Idle && generation == gen;
    }
    constexpr void Clear(Result why) {
        phase = Phase::Idle; last = why; remaining = 0; joinWatchdog = 0; rider = -1; sawBind = false;
    }
    constexpr bool Start(unsigned gen, int slot, bool coop) {
        if (!coop || slot < 0 || slot > 1 || Active(gen)) return false;
        generation = gen; rider = slot; phase = Phase::Joining;
        remaining = GraceTicks; joinWatchdog = TransitTicks; sawBind = false; last = Result::None;
        return true;
    }
    constexpr bool Join(unsigned gen, int slot) {
        if (!Active(gen) || phase != Phase::Joining || slot != 1-rider) return false;
        remaining = 1; last = Result::Joined; return true;
    }
    constexpr bool TickEntrance(unsigned gen) {
        if (!Active(gen) || phase != Phase::Joining || !remaining) return false;
        if (--remaining) return false;
        if (last != Result::Joined) last = Result::GraceExpired;
        phase = Phase::NativeTransit; remaining = TransitTicks; return true;
    }
    constexpr void ObserveStage(unsigned gen, bool coop, bool requested) {
        if (!coop || !requested) {
            if (phase == Phase::StageRequested) Clear(Result::Invalid);
            return;
        }
        if (Active(gen) && phase == Phase::StageRequested) return;
        generation = gen; phase = Phase::StageRequested;
        remaining = TransitTicks; rider = -1; sawBind = false;
        last = Result::None;
    }
    // Independent poll watchdog: never change native load flags or nerves.
    constexpr Result Watchdog(unsigned gen) {
        if (!Active(gen)) return Result::None;
        if (phase == Phase::Joining) {
            if (joinWatchdog && --joinWatchdog == 0) { Clear(Result::Timeout); return last; }
            return Result::None;
        }
        if (remaining && --remaining == 0) { Clear(Result::Timeout); return last; }
        return Result::None;
    }
    constexpr Result Tick(unsigned gen, bool valid, bool bound) {
        if (!Active(gen)) return Result::None;
        if (!valid) { Clear(Result::Invalid); return last; }
        if (phase == Phase::Joining) { if (bound) sawBind = true; return Result::None; }
        if (phase == Phase::NativeTransit) {
            if (bound) sawBind = true;
            else if (sawBind) { Clear(Result::Exit); return last; }
        }
        return Result::None;
    }
};
constexpr bool CheckPolicy() {
    Engine e;
    if (!e.Start(1, 0, true) || e.Join(1, 0) || !e.Join(1, 1)) return false;
    if (!e.TickEntrance(1) || e.Tick(1, true, true) != Result::None) return false;
    if (e.Tick(1, true, false) != Result::Exit || e.Active(1)) return false;
    e.ObserveStage(2, true, true);
    if (!e.Active(2) || e.Active(3)) return false;
    e.Clear(Result::SceneReset);
    return !e.Active(2);
}
static_assert(CheckPolicy());
}
