#include "program/player_context.hpp"
#include "program/air_bubble_ownership.hpp"
#include "program/warp_window.hpp"
#include <cassert>

using namespace ocoop::context;
using namespace ocoop::ownership;

int main() {
    static_assert(CheckPolicy());
    static_assert(ocoop::warp::CheckJoinWindow());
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
    // Native registry snapshots are stack-local, unique and generation-bound.
    auto roster = ReadRoster<void*>(generation, 2, [&](int slot) -> void* {
        return slot ? &p2 : &p1;
    });
    assert(roster.valid && roster.At(0, generation) == &p1);
    assert(roster.ContextFor(&p2, generation).Slot(generation) == 1);
    assert(roster.PartnerSlot(&p1, generation) == 1);
    assert(roster.PartnerSlot(&p2, generation) == 0);
    assert(roster.PartnerSlot(&item, generation) == kUnknown);
    assert(roster.At(0, generation + 1) == nullptr);
    assert(roster.PartnerSlot(&p1, generation + 1) == kUnknown);
    auto solo = ReadRoster<void*>(generation, 2, [&](int slot) -> void* {
        return slot ? nullptr : &p1;
    });
    assert(solo.valid && solo.PartnerSlot(&p1, generation) == kUnknown);
    const auto duplicate = ReadRoster<void*>(generation, 2, [&](int) -> void* { return &p1; });
    assert(!duplicate.valid && duplicate.ContextFor(&p1, generation).Slot(generation) == kUnknown);
    unsigned reads = 0;
    const auto invalid = ReadRoster<void*>(generation, 4, [&](int) -> void* {
        ++reads; ++generation; return &p1;
    });
    assert(!invalid.valid && reads == 1 && invalid.At(0, generation) == nullptr);
    // Controller mapping remains distinct, no guessed port or stale owner.
    const Ports ports{6, 2, generation};
    const auto controller = ports.Resolve(2, generation);
    assert(ports.Distinct(generation) && controller.owner.source == Source::Controller);
    assert(controller.Slot(generation) == 1 && ports.PortFor(controller, generation) == 2);
    assert(ports.Resolve(6, generation).Slot(generation) == 0);
    assert(ports.Resolve(-1, generation).Slot(generation) == kUnknown);
    const Ports ambiguous{2, 2, generation};
    assert(!ambiguous.Distinct(generation));
    assert(ambiguous.Resolve(2, generation).Slot(generation) == kUnknown);
    assert(ports.PortFor(controller, generation + 1) == -1);
    const Ports disconnected{-1, 2, generation};
    assert(!disconnected.Distinct(generation));
    // Distance is a heuristic, not direct actor ownership. Native tie stays P1.
    assert(Nearest(generation, true, 10, true, 4, true).Slot(generation) == 1);
    assert(Nearest(generation, true, 4, true, 4, true).Slot(generation) == 0);
    assert(Nearest(generation, false, 0, true, 4, true).Slot(generation) == kUnknown);
    assert(Nearest(generation, false, 0, true, 4, false).owner.source == Source::Proximity);
    // Native acceptance cannot manufacture ownership for a stale event.
    const auto event = Event(controller, EventKind::Shop);
    assert(Accepted(event, generation, true).Slot(generation) == 1);
    assert(Accepted(event, generation, false).Slot(generation) == kUnknown);
    EventFrame current{EventKind::Moon, DirectOwner(0), generation};
    {
        EventScope scope(current, generation, event);
        assert(current.kind == EventKind::Shop && current.owner.source == Source::Controller);
    }
    assert(current.kind == EventKind::Moon);
    ++generation;
    {
        EventScope scope(current, generation, event);
        assert(current.owner.slot == kUnknown);
        ++generation;
        current = {EventKind::Transition, {}, generation};
    }
    assert(current.kind == EventKind::Transition && current.generation == generation);
    assert(Accepted(event, generation, true).Slot(generation) == kUnknown);
}
