#include "program/transition_policy.hpp"
#include <cassert>
using namespace ocoop::transition;
int main() {
    for (int rider = 0; rider < 2; ++rider) {
        Engine e;
        assert(!e.Start(7, rider, false));
        assert(!e.Start(7, -1, true));
        assert(e.Start(7, rider, true));
        assert(!e.Start(7, 1-rider, true));
        assert(!e.Join(8, 1-rider));
        assert(!e.Join(7, rider));
        for (unsigned i=1; i<Engine::GraceTicks; ++i) assert(!e.TickEntrance(7));
        assert(e.TickEntrance(7));
        assert(e.last == Result::GraceExpired);
        assert(!e.Join(7, 1-rider));
        assert(!e.TickEntrance(7));
        assert(e.Tick(7, true, true) == Result::None);
        assert(e.Tick(7, true, false) == Result::Exit);
        assert(!e.Active(7));
        assert(e.Start(7, rider, true));
        assert(e.Join(7, 1-rider));
        assert(e.TickEntrance(7));
        assert(e.last == Result::Joined);
        for (unsigned i=1; i<Engine::TransitTicks; ++i) assert(e.Watchdog(7) == Result::None);
        assert(e.Watchdog(7) == Result::Timeout);
        assert(!e.Active(7));
        assert(e.Start(7, rider, true));
        for (unsigned i=1; i<Engine::TransitTicks; ++i) assert(e.Watchdog(7) == Result::None);
        assert(e.Watchdog(7) == Result::Timeout);
        assert(e.Start(7, rider, true));
        assert(e.Tick(7, false, false) == Result::Invalid);
        assert(e.Start(7, rider, true));
        e.ObserveStage(7, true, true);
        assert(e.phase == Phase::StageRequested);
        assert(!e.Join(7, 1-rider));
        assert(e.Watchdog(7) == Result::None);
        auto remaining = e.remaining;
        e.ObserveStage(7, true, true);
        assert(e.remaining == remaining);
        e.ObserveStage(7, true, false);
        assert(!e.Active(7));
        assert(e.Start(7, rider, true));
        assert(!e.Active(8));
        e.Clear(Result::SceneReset);
        assert(!e.Active(7));
    }
    assert(CheckPolicy());
}
