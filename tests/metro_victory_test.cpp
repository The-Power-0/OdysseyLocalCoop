#include "program/metro_victory.hpp"
#include <cassert>
using namespace ocoop::metro;
int main() {
    assert(CheckPolicy());
    Victory v{};
    // A normal Moon, unrelated city state, or solo boss cannot arm protection.
    assert(!v.Observe(1, true, Phase::MainMoon));
    assert(!v.Observe(1, true, Phase::CityEnd));
    assert(!v.Begin(1, false, 10));
    assert(v.Begin(1, true, 10));
    assert(v.Active(1, true));
    for (unsigned i=1; i<Victory::WarningTicks; ++i) assert(!v.Tick(1, true));
    assert(v.Tick(1, true));
    assert(!v.Begin(1, true, 10)); // repeated boss callback cannot reset watchdog
    assert(!v.Begin(1, true, 11)); // another actor cannot steal the guard
    assert(v.ticks == Victory::WarningTicks);
    for (unsigned i=Victory::WarningTicks+1; i<Victory::FinalWarningTicks; ++i)
        assert(!v.Tick(1, true));
    assert(v.Tick(1, true));
    assert(!v.Tick(1, true));
    assert(v.Active(1, true)); // timeout reports, never forces progression
    assert(v.Observe(1, true, Phase::MainMoon));
    assert(v.Observe(1, true, Phase::WipeClose));
    assert(!v.Observe(1, true, Phase::WipeClose));
    assert(v.Observe(1, true, Phase::WipeWait));
    assert(v.Observe(1, true, Phase::CityEnd));
    assert(v.Observe(1, true, Phase::StageRequested));
    assert(!v.Observe(1, true, Phase::WipeWait));
    assert(!v.Active(2, true));
    assert(!v.Active(1, false));
    assert(!v.Tick(2, true));
    v.Reset();
    assert(!v.Active(1, true));
    assert(v.Begin(2, true, 10)); // same address in rebuilt scene is new
    assert(v.Observe(2, true, Phase::CityEnd)); // missed intermediate callbacks
    assert(v.ticks == 0);
}
