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
    return 0;
}
