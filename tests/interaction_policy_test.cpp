#include "program/interaction_policy.hpp"
#include <cassert>
using namespace ocoop::interaction;
using ocoop::ownership::DirectOwner;
int main() {
    constexpr unsigned gen = 7;
    MoonLedger moons;
    const EventFrame p1{EventKind::Moon, DirectOwner(0), gen};
    const EventFrame p2{EventKind::Moon, DirectOwner(1), gen};
    assert(!moons.Remember(0, p2, gen, true, true));
    assert(!moons.Remember(1, p2, gen, false, true));
    assert(!moons.Remember(1, p2, gen+1, true, true));
    assert(!moons.Remember(1, {EventKind::Boss, DirectOwner(1), gen}, gen, true, true));
    assert(!moons.Remember(1, {EventKind::Moon, {1, Source::Proximity}, gen}, gen, true, true));
    assert(!moons.HasP2(gen));
    assert(moons.Remember(1, p2, gen, true, true));
    assert(moons.HasP2(gen));
    assert(!moons.HasP2(gen+1));
    assert(!moons.Remember(2, p1, gen, true, false)); // 2D or repeat
    assert(moons.Remember(3, p1, gen, true, true));
    assert(moons.Find(1, gen).Slot(gen) == 1);
    assert(moons.Find(3, gen).Slot(gen) == 0);
    assert(moons.Find(2, gen).Slot(gen) == -1);
    assert(!moons.Remember(1, p1, gen, true, true)); // conflict
    assert(moons.Find(1, gen).Slot(gen) == -1);
    assert(!moons.Remember(1, p2, gen, true, true));
    assert(moons.Remember(4, {EventKind::Moon, {1, Source::Capture}, gen}, gen, true, true));
    assert(moons.Find(4, gen).Slot(gen) == 1);
    assert(moons.Remember(5, {EventKind::Moon, {0, Source::Cap}, gen}, gen, true, true));
    assert(moons.Remember(6, p2, gen, true, true)); // bounded eviction
    assert(moons.Find(1, gen).Slot(gen) == -1);
    assert(moons.Find(6, gen+1).Slot(gen+1) == -1);
    const auto owner = moons.Find(6, gen);
    assert(RouteMoonGetter(owner, gen, gen, 10, 10, 20, 20, 30));
    assert(!RouteMoonGetter(owner, gen, gen+1, 10, 10, 20, 20, 30));
    assert(!RouteMoonGetter(owner, gen, gen, 10, 11, 20, 20, 30));
    assert(!RouteMoonGetter(owner, gen, gen, 10, 10, 20, 21, 30));
    assert(!RouteMoonGetter(owner, gen, gen, 10, 10, 20, 20, 20));
    assert(!RouteMoonGetter(owner, gen, gen, 10, 10, 20, 20, 0));
    assert(!RouteMoonGetter(moons.Find(5, gen), gen, gen, 10, 10, 20, 20, 30));
    assert(!RouteMoonGetter(moons.Find(1, gen), gen, gen, 10, 10, 20, 20, 30));
    moons.Reset();
    assert(moons.Find(6, gen).Slot(gen) == -1);
    for (int slot = 0; slot < 2; ++slot) {
        DemoShield shield;
        shield.Begin(gen, 10+slot);
        assert(shield.Owns(gen, 10+slot));
        assert(shield.Owns(gen, 10+slot)); // duplicate start preserves record
        assert(!shield.Owns(gen+1, 10+slot));
        assert(!shield.Release(gen, 20+slot)); // replaced capture
        shield.Begin(gen, 10+slot);
        assert(shield.Release(gen, 10+slot));
        assert(!shield.Release(gen, 10+slot)); // duplicate end
    }
    const ocoop::context::Ports ports{2, 4, gen};
    const auto a = TalkOwner(ports, gen, 1, true, true);
    const auto b = TalkOwner(ports, gen, 2, true, true);
    assert(a.Slot(gen) == 0 && b.Slot(gen) == 1);
    assert(TalkOwner(ports, gen, 3, true, true).Slot(gen) == -1);
    assert(TalkOwner(ports, gen, 2, true, false).Slot(gen) == -1);
    assert(TalkOwner({2, 2, gen}, gen, 2, true, true).Slot(gen) == -1);
    assert(RouteTalk(a, 2, ports, gen, true) == TalkRoute::Owner);
    assert(RouteTalk(b, 4, ports, gen, true) == TalkRoute::Owner);
    assert(RouteTalk(b, 4, ports, gen, false) == TalkRoute::Blocked);
    assert(RouteTalk(b, 4, {4, 2, gen}, gen, true) == TalkRoute::Blocked);
    assert(RouteTalk(b, 4, ports, gen+1, true) == TalkRoute::Native);
    for (unsigned flags=0; flags<8; ++flags) {
        const bool self=flags & 1, partner=flags & 2, transition=flags & 4;
        assert(RecoveryDeferred(true, true, self, partner, transition) == (flags!=0));
        assert(!RecoveryDeferred(true, false, self, partner, transition));
        assert(!RecoveryDeferred(false, true, self, partner, transition));
    }
    assert(CheckPolicy());
}
