#pragma once
#include "program/player_ownership.hpp"

namespace ocoop::context {
using ownership::Owner;
using ownership::Availability;
using ownership::kUnknown;

// Value-only token. No player, holder, or sensor pointers can escape an event.
struct PlayerContext {
    Owner owner{};
    unsigned generation = 0;
    constexpr int Slot(unsigned current) const {
        return generation == current && ownership::ValidSlot(owner.slot)
            ? owner.slot : kUnknown;
    }


};

// All native lookups in a resolution must belong to the same scene, not just
// each individual lookup. A nested scene rebuild invalidates the entire scan.
template<class Resolve>
PlayerContext ResolveContext(const unsigned& generation, Resolve resolve) {
    const unsigned entered = generation;
    const Owner owner = resolve();
    return {entered == generation ? owner : Owner{}, entered};
}

enum class Effect { Native, PrivateP2, Skip };
constexpr Effect Personal(PlayerContext context, unsigned current) {
    if (context.generation != current) return Effect::Skip;
    return context.Slot(current) == 1 ? Effect::PrivateP2 : Effect::Native;
}

// Delayed, item-specific award: unlike a generic native health call, an
// unresolved co-op oxygen pickup must not silently refill player one.
constexpr Effect Oxygen(PlayerContext context, unsigned current, bool coop,
                        Availability recipient) {
    if (context.generation != current) return Effect::Skip;
    const int slot = context.Slot(current);
    if (slot == 1)
        return recipient == Availability::Active ? Effect::PrivateP2 : Effect::Skip;
    if (slot == 0) return Effect::Native;
    return !coop && slot == kUnknown ? Effect::Native : Effect::Skip;
}

// Shared upgrade / full-heal policy: native P1 logic remains authoritative;
// P2 receives the same scene-local effect only while initialized and live.
constexpr bool SharedP2(unsigned entered, unsigned current,
                        bool initialized, bool terminal) {
    return entered == current && initialized && !terminal;
}

// Non-mutating policy smoke test used by both host tests and Development Lab.
constexpr bool CheckPolicy() {
    const PlayerContext first{ownership::DirectOwner(0), 7};
    const PlayerContext second{ownership::DirectOwner(1), 7};
    const PlayerContext unknown{{}, 7};
    return Personal(first, 7) == Effect::Native &&
           Personal(second, 7) == Effect::PrivateP2 &&
           Personal(second, 8) == Effect::Skip &&
           Oxygen(second, 7, true, Availability::Active) == Effect::PrivateP2 &&
           Oxygen(second, 7, true, Availability::Down) == Effect::Skip &&
           Oxygen(unknown, 7, true, Availability::Active) == Effect::Skip &&
           Oxygen(unknown, 7, false, Availability::Missing) == Effect::Native &&
           SharedP2(7, 7, true, false) && !SharedP2(7, 8, true, false);
}
}
