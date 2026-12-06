#include "program/air_bubble_ownership.hpp"
#include <cassert>

using ocoop::air_bubble::PendingPickups;
using ocoop::ownership::kUnknown;

int main() {
    PendingPickups<2> pickups;
    int bubbleA = 0, bubbleB = 0, bubbleC = 0;
    assert(pickups.Remember(&bubbleA, 1, 1));
    assert(pickups.Remember(&bubbleB, 0, 1));
    // Reversed award order preserves independent oxygen ownership.
    assert(pickups.Take(&bubbleB, 1) == 0);
    assert(pickups.Take(&bubbleA, 1) == 1);
    assert(pickups.Take(&bubbleA, 1) == kUnknown);
    assert(pickups.Remember(&bubbleA, 1, 1));
    pickups.Forget(&bubbleA, 1); // recycled bubble
    assert(pickups.Take(&bubbleA, 1) == kUnknown);
    assert(pickups.Remember(&bubbleA, 1, 1));
    assert(pickups.Remember(&bubbleB, 0, 1));
    assert(!pickups.Remember(&bubbleC, 1, 1));
    // Stage change invalidates previous pending pickups.
    assert(pickups.Take(&bubbleA, 2) == kUnknown);
    assert(pickups.Remember(&bubbleC, 1, 2));
    assert(pickups.Remember(&bubbleA, 0, 2));
    assert(pickups.Take(&bubbleC, 2) == 1);
    assert(pickups.Take(&bubbleA, 2) == 0);
    assert(!pickups.Remember(&bubbleB, kUnknown, 2));
}
