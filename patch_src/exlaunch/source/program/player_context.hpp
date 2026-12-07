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

enum class Effect { Native, PrivateP2, Skip, Shared };
constexpr Effect Personal(PlayerContext context, unsigned current) {
    if (context.generation != current) return Effect::Skip;
    return context.Slot(current) == 1 ? Effect::PrivateP2 : Effect::Native;
}

// Native collection proves the award even when a capture alias is unknown.
// Co-op oxygen is shared; stale and duplicate awards never route to P1.
constexpr Effect Oxygen(PlayerContext context, unsigned current, bool coop, bool accepted) {
    if (context.generation != current) return Effect::Skip;
    if (!coop) return Effect::Native;
    return accepted ? Effect::Shared : Effect::Skip;
}
constexpr bool OxygenEligible(Availability state) { return state == Availability::Active; }

// The additional P2 stage-area poll must never run during a native transition,
// demo, or terminal state. Native P1 and scripted pylon paths remain intact.
constexpr bool StagePollAllowed(unsigned entered, unsigned current, bool coop,
                                bool requested, Availability recipient, bool demo) {
    return entered == current && coop && !requested &&
           recipient == Availability::Active && !demo;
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
           Oxygen(second, 7, true, true) == Effect::Shared &&
           Oxygen(first, 7, true, true) == Effect::Shared &&
           Oxygen(unknown, 7, true, false) == Effect::Skip &&
           Oxygen(unknown, 7, false, false) == Effect::Native &&
           OxygenEligible(Availability::Active) && !OxygenEligible(Availability::Down) &&
           StagePollAllowed(7, 7, true, false, Availability::Active, false) &&
           !StagePollAllowed(7, 7, true, false, Availability::Active, true) &&
           SharedP2(7, 7, true, false) && !SharedP2(7, 8, true, false);
}
}
