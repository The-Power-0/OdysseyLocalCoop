#include "program/player_ownership.hpp"
#include <cassert>

using namespace ocoop::ownership;

int main() {
    int p1 = 1, p2 = 2, oldHolder = 3, newHolder = 4, other = 5;
    const void* actors[4] = {&p1, &p2, nullptr, nullptr};
    auto lookup = [&](int i) { return actors[i]; };
    assert(ResolveSlot(&p1, 2, lookup) == 0);
    assert(ResolveSlot(&p2, 2, lookup) == 1);
    assert(ResolveSlot(nullptr, 2, lookup) == kUnknown);
    assert(ResolveSlot(&other, 2, lookup) == kUnknown);
    assert(ResolveSlot(&p2, 5, lookup) == kUnknown);
    actors[0] = &p2;
    assert(ResolveSlot(&p2, 2, lookup) == kUnknown);
    actors[0] = &p1;

    QueryFrame current{};
    assert(Select(current, &oldHolder, 0) == 0);
    {
        QueryScope pipe(current, {&oldHolder, 1, false, nullptr});
        assert(Select(current, &oldHolder, 0) == 1);
        assert(Select(current, &oldHolder, 1) == 1);
        assert(Select(current, &oldHolder, 2) == 2);
        assert(Select(current, &newHolder, 0) == 0);
        assert(Select(current, nullptr, 0) == 0);
        {
            QueryScope unknown(current, {});
            assert(Select(current, &oldHolder, 0) == 0);
        }
        {
            QueryScope painting(current, {&newHolder, 2, false, nullptr});
            assert(Select(current, &oldHolder, 0) == 0);
            assert(Select(current, &newHolder, 0) == 2);
        }
        {
            const void* observed = nullptr;
            QueryScope raw(current, {nullptr, kUnknown, true, &observed});
            assert(Select(current, &oldHolder, 0) == 0);
            assert(observed == &oldHolder);
            assert(Select(current, &newHolder, 1) == 1);
            assert(observed == &oldHolder);
        }
        assert(Select(current, &oldHolder, 0) == 1);
    }
    assert(Select(current, &oldHolder, 0) == 0);
    assert(current.holder == nullptr && current.observedHolder == nullptr);

    // Scene teardown and single-player: identities come from a fresh lookup,
    // not from the previous interaction or from controller slot guesses.
    actors[0] = &other;
    actors[1] = nullptr;
    assert(ResolveSlot(&p1, 2, lookup) == kUnknown);
    assert(ResolveSlot(&p2, 2, lookup) == kUnknown);
    assert(ResolveSlot(&other, 2, lookup) == 0);
    assert(Select(current, &newHolder, 0) == 0);
    actors[1] = &p2;
    assert(ResolveSlot(&p2, 2, lookup) == 1);
    // A scene rebuild can occur while nested native calls are still on stack.
    // Even if allocator reuses the same holder address, neither scope can
    // resurrect old ownership after invalidation.
    const unsigned originalGeneration = current.generation;
    {
        QueryScope outer(current, {&oldHolder, 1, false, nullptr});
        {
            QueryScope inner(current, {&oldHolder, 2, false, nullptr});
            Invalidate(current);
            assert(current.generation == originalGeneration + 1);
            assert(Select(current, &oldHolder, 0) == 0);
            {
                QueryScope newScene(current, {&oldHolder, 1, false, nullptr});
                assert(Select(current, &oldHolder, 0) == 1);
            }
            assert(Select(current, &oldHolder, 0) == 0);
        }
        assert(Select(current, &oldHolder, 0) == 0);
    }
    assert(current.generation == originalGeneration + 1);
    assert(current.holder == nullptr);
    assert(Classify(false, false, false) == Availability::Missing);
    assert(Classify(true, false, false) == Availability::Uninitialized);
    assert(Classify(true, true, false) == Availability::Active);
    assert(Classify(true, true, true) == Availability::Down);
    assert(Classify(true, false, true) == Availability::Down);
    // Health pickup ownership: direct actors, caps and active captures.
    int cap1 = 10, cap2 = 11, capture1 = 12, capture2 = 13;
    ActorIdentity ids[2] = {{&p1, &cap1, &capture1}, {&p2, &cap2, &capture2}};
    auto identities = [&](int i) { return ids[i]; };
    assert(ResolveRelated(&p1, 2, identities).slot == 0);
    assert(ResolveRelated(&p2, 2, identities).source == Source::Actor);
    assert(ResolveRelated(&cap1, 2, identities).slot == 0);
    assert(ResolveRelated(&cap2, 2, identities).source == Source::Cap);
    assert(ResolveRelated(&capture2, 2, identities).slot == 1);
    assert(ResolveRelated(&capture1, 2, identities).source == Source::Capture);
    ids[1].capture = nullptr; // released capture must not retain ownership
    assert(ResolveRelated(&capture2, 2, identities).slot == kUnknown);
    ids[1].capture = &capture1; // conflicting ownership must not be guessed
    assert(ResolveRelated(&capture1, 2, identities).slot == kUnknown);
    ids[1].cap = &p1; // direct native actor has precedence
    assert(ResolveRelated(&p1, 2, identities).slot == 0);
    ids[1] = {}; // solo mode / actor teardown
    assert(ResolveRelated(&cap2, 2, identities).slot == kUnknown);
    assert(ResolveRelated(&other, 2, identities).source == Source::Unknown);
    // A semantic event must not redirect any native query by itself.
    EventFrame active{};
    {
        EventScope moon(active, current.generation, EventKind::Moon, DirectOwner(1));
        const EventFrame snapshot = active;
        assert(active.owner.slot == 1 && active.kind == EventKind::Moon);
        assert(Select(current, &oldHolder, 0) == 0);
        assert(AcceptedSlot(snapshot, current.generation, false) == kUnknown);
        assert(AcceptedSlot(snapshot, current.generation, true) == 1);
        {
            EventScope boss(active, current.generation, EventKind::Boss, {});
            assert(active.kind == EventKind::Boss);
            assert(AcceptedSlot(active, current.generation, true) == kUnknown);
        }
        assert(active.kind == EventKind::Moon && active.owner.slot == 1);
        {
            EventScope capture(active, current.generation, EventKind::Capture,
                               DirectOwner(0));
            assert(AcceptedSlot(active, current.generation, true) == 0);
            Invalidate(current);
            active = {};
            active.generation = current.generation;
            assert(AcceptedSlot(snapshot, current.generation, true) == kUnknown);
        }
        assert(active.kind == EventKind::None);
    }
    assert(active.kind == EventKind::None);
    assert(active.generation == current.generation);
    // Scene-local callbacks (health pickups, assist recovery, demo shields).
    GenerationValue<const void*> item;
    GenerationValue<bool> assist;
    {
        GenerationScope<const void*> pickup(item, current.generation, &p2);
        assert(item.Get(current.generation) == &p2);
        {
            GenerationScope<const void*> nested(item, current.generation, nullptr);
            assert(item.Get(current.generation) == nullptr);
        }
        assert(item.Get(current.generation) == &p2);
        {
            GenerationScope<bool> recovery(assist, current.generation, true);
            assert(assist.Get(current.generation));
            Invalidate(current);
            assert(!assist.Get(current.generation));
            assert(item.Get(current.generation) == nullptr);
            {
                GenerationScope<const void*> next(item, current.generation, &p1);
                assert(item.Get(current.generation) == &p1);
            }
            assert(item.Get(current.generation) == nullptr);
        }
    }
    assert(item.Get(current.generation) == nullptr);
    assert(!assist.Get(current.generation));
    // Door routing is opt-in, direct P2 bind only, and never guesses a sender.
    assert(RouteDoor(true, true, DirectOwner(1)));
    assert(!RouteDoor(false, true, DirectOwner(1)));
    assert(!RouteDoor(true, false, DirectOwner(1)));
    assert(!RouteDoor(true, true, DirectOwner(0)));
    assert(!RouteDoor(true, true, {}));
    assert(!RouteDoor(true, true, {1, Source::Cap}));
    assert(!RouteDoor(true, true, {1, Source::Capture}));
    assert(CandidateDoorEntry(0xa9bf7bfdu)); // stp x29,x30,[sp,#-16]!
    assert(CandidateDoorEntry(0xd10103ffu)); // sub sp,sp,#64
    assert(!CandidateDoorEntry(0x14000000u)); // branch
    assert(!CandidateDoorEntry(0xd65f03c0u)); // return
    assert(!CandidateDoorEntry(0x90000000u)); // adrp
    return 0;
}
