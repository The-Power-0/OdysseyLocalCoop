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
    constexpr bool Current(unsigned current) const { return generation == current; }
};

// All native lookups in a resolution must belong to the same scene, not just
// each individual lookup. A nested scene rebuild invalidates the entire scan.
template<class Resolve>
PlayerContext ResolveContext(const unsigned& generation, Resolve resolve) {
    const unsigned entered = generation;
    const Owner owner = resolve();
    return {entered == generation ? owner : Owner{}, entered};
}

// A stack-local snapshot of the native registry. Never store this across
// callbacks; only PlayerContext (values) may survive a native event.
template<class Actor> struct Roster {
    Actor actors[ownership::kSlotCount]{};
    unsigned generation = 0;
    bool valid = false;

    Actor At(int slot, unsigned current) const {
        return valid && generation == current && ownership::ValidSlot(slot)
            ? actors[slot] : Actor{};
    }
    PlayerContext ContextFor(Actor actor, unsigned current) const {
        return {ownership::DirectOwner(ownership::ResolveSlot(actor,
            ownership::kSlotCount, [&](int i) { return At(i, current); })), generation};
    }
    int PartnerSlot(Actor actor, unsigned current) const {
        const int self = ContextFor(actor, current).Slot(current);
        if (self == kUnknown) return kUnknown;
        for (int i = 0; i < ownership::kSlotCount; ++i)
            if (i != self && At(i, current) && At(i, current) != actor) return i;
        return kUnknown;
    }
};

template<class Actor, class Lookup>
Roster<Actor> ReadRoster(const unsigned& generation, int count, Lookup lookup) {
    Roster<Actor> result{};
    result.generation = generation;
    if (count < 0 || count > ownership::kSlotCount) return result;
    for (int i = 0; i < count; ++i) {
        if (result.generation != generation) return result;
        result.actors[i] = lookup(i);
        for (int j = 0; j < i; ++j)
            if (result.actors[i] && result.actors[i] == result.actors[j]) return result;
    }
    result.valid = result.generation == generation;
    return result;
}

// Controller ports are not holder slots; reject ambiguous/disconnected
// mappings instead of letting P2 steal P1's controller on reconnect.
struct Ports {
    int first = -1, second = -1;
    unsigned generation = 0;
    constexpr bool Distinct(unsigned current) const {
        return generation == current && first >= 0 && second >= 0 && first != second;
    }
    constexpr PlayerContext Resolve(int port, unsigned current) const {
        if (generation != current || port < 0 || (first == port && second == port))
            return {{}, generation};
        return {{port == first ? 0 : port == second ? 1 : kUnknown,
                 port == first || port == second ? ownership::Source::Controller : ownership::Source::Unknown}, generation};
    }
    constexpr int PortFor(PlayerContext context, unsigned current) const {
        const int slot = context.Slot(current);
        const int port = slot == 0 ? first : slot == 1 ? second : -1;
        return slot != kUnknown && Resolve(port, current).Slot(current) == slot ? port : -1;
    }
};

constexpr ownership::EventFrame Event(PlayerContext context, ownership::EventKind kind) {
    return {kind, context.owner, context.generation};
}
constexpr PlayerContext Accepted(ownership::EventFrame event, unsigned current, bool accepted) {
    return {ownership::AcceptedSlot(event, current, accepted) == kUnknown ? Owner{} : event.owner,
            event.generation};
}

// Non-authoritative distance selection, only for adapters with no native
// sender (talk prompts and anonymous reward countup). Ties preserve P1.
constexpr PlayerContext Nearest(unsigned generation, bool first, float d1,
                                bool second, float d2, bool requireBoth) {
    if ((requireBoth && (!first || !second)) || (!first && !second)) return {{}, generation};
    return {{second && (!first || d2 < d1) ? 1 : 0, ownership::Source::Proximity}, generation};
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
