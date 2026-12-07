#include "program/player_context.hpp"
#include "program/air_bubble_ownership.hpp"
#include <cassert>

using namespace ocoop::context;
using namespace ocoop::ownership;

int main() {
    static_assert(CheckPolicy());
    unsigned generation = 4;
    int p1 = 0, p2 = 0, cap = 0, capture = 0, item = 0;
    ActorIdentity ids[2] = {{&p1, nullptr, nullptr}, {&p2, &cap, &capture}};
    auto resolve = [&](const void* sender) {
        return ResolveContext(generation, [&] {
            return ResolveRelated(sender, 2, [&](int i) { return ids[i]; });
        });
    };
    assert(resolve(&p1).Slot(generation) == 0);
    assert(resolve(&p2).Slot(generation) == 1);
    assert(resolve(&cap).owner.source == Source::Cap);
    const auto captured = resolve(&capture);
    assert(captured.owner.source == Source::Capture);
    assert(Personal(captured, generation) == Effect::PrivateP2);
    ids[1].capture = nullptr;
    assert(resolve(&capture).Slot(generation) == kUnknown);
    ids[0].cap = &cap;
    assert(resolve(&cap).Slot(generation) == kUnknown);
    // Earlier accepted capture ownership remains valid after release.
    ocoop::air_bubble::PendingPickups<2> pending;
    assert(pending.Remember(&item, captured));
    const auto award = pending.TakeContext(&item, generation);
    assert(award.owner.source == Source::Capture);
    assert(Oxygen(award, generation, true, true) == Effect::Shared);
    assert(!OxygenEligible(Availability::Missing));
    assert(!OxygenEligible(Availability::Uninitialized));
    assert(!OxygenEligible(Availability::Down));
    assert(OxygenEligible(Availability::Active));
    bool accepted = false;
    assert(Oxygen(pending.TakeContext(&item, generation, &accepted), generation, true,
                  false) == Effect::Skip && !accepted);
    // P1 and P2 both trigger shared refills; a confirmed unknown alias does too.
    assert(Oxygen(resolve(&p1), generation, true, true) == Effect::Shared);
    assert(Oxygen(resolve(&p2), generation, true, true) == Effect::Shared);
    assert(pending.RememberAccepted(&item, resolve(&item)));
    const auto unknown = pending.TakeContext(&item, generation, &accepted);
    assert(accepted && unknown.Slot(generation) == kUnknown);
    assert(Oxygen(unknown, generation, true, accepted) == Effect::Shared);
    assert(Oxygen(resolve(&item), generation, false, false) == Effect::Native);
    assert(StagePollAllowed(generation, generation, true, false, Availability::Active, false));
    assert(!StagePollAllowed(generation, generation, true, true, Availability::Active, false));
    assert(!StagePollAllowed(generation, generation, true, false, Availability::Down, false));
    assert(!StagePollAllowed(generation, generation, true, false, Availability::Active, true));
    assert(!StagePollAllowed(generation, generation+1, true, false, Availability::Active, false));
    assert(!StagePollAllowed(generation, generation, false, false, Availability::Active, false));
    // Nested scene changes invalidate complete scans and outstanding awards.
    assert(pending.Remember(&item, captured));
    const auto stale = ResolveContext(generation, [&] {
        ++generation;
        return DirectOwner(1);
    });
    assert(stale.Slot(generation) == kUnknown);
    assert(Oxygen(pending.TakeContext(&item, generation), generation, false,
                  false) == Effect::Skip);
    assert(Personal(stale, generation) == Effect::Skip);
    assert(Oxygen(captured, generation, false, true) == Effect::Skip);
    assert(!SharedP2(4, generation, true, false));
    assert(!SharedP2(generation, generation, false, false));
    assert(!SharedP2(generation, generation, true, true));
    assert(SharedP2(generation, generation, true, false));
}
