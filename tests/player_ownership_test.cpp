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
    return 0;
}
