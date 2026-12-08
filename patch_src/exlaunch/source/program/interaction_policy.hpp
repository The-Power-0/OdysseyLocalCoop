#pragma once
#include "program/player_context.hpp"

namespace ocoop::interaction {
using ownership::EventFrame;
using ownership::EventKind;
using ownership::Source;
using context::PlayerContext;

// Opaque event identity (compared, never dereferenced), scoped to one scene.
// Keep a small bounded history so a different 2D/repeat Moon cannot erase the
// exact accepted 3D Moon needed by deferred native animation callbacks.
struct MoonLedger {
    struct Entry { std::uintptr_t key = 0; EventFrame event{}; };
    static constexpr unsigned Capacity = 4;
    Entry entries[Capacity]{};
    unsigned next = 0;
    constexpr void Reset() { for (auto& e : entries) e = {}; next = 0; }
    constexpr bool Remember(std::uintptr_t key, EventFrame event, unsigned gen,
                            bool accepted, bool fresh3d) {
        if (!key || !accepted || !fresh3d || event.kind != EventKind::Moon ||
            event.generation != gen) return false;
        const int slot = ownership::AcceptedSlot(event, gen, true);
        if (slot < 0 || slot > 1 || (event.owner.source != Source::Actor &&
            event.owner.source != Source::Cap && event.owner.source != Source::Capture)) return false;
        for (auto& e : entries) {
            if (e.key != key || e.event.generation != gen) continue;
            // Conflicting ownership for one accepted identity is ambiguous;
            // keep it non-routable rather than allowing a late duplicate to steal.
            if (e.event.owner.slot != slot) e.event.owner = {};
            return e.event.owner.slot == slot;
        }
        entries[next] = {key, event};
        next = (next+1) % Capacity;
        return true;
    }
    constexpr bool HasP2(unsigned gen) const {
        for (const auto& e : entries)
            if (e.key && ownership::AcceptedSlot(e.event, gen, true) == 1) return true;
        return false;
    }
    constexpr PlayerContext Find(std::uintptr_t key, unsigned gen) const {
        if (key) for (const auto& e : entries)
            if (e.key == key && e.event.generation == gen)
                return context::Accepted(e.event, gen, true);
        return {{}, gen};
    }
};

// Native direct scene-getter adapter: never redirect a different holder,
// an ambiguous Moon, or a player pair rebuilt during native lookup.
constexpr bool RouteMoonGetter(PlayerContext owner, unsigned gen, unsigned current,
                               std::uintptr_t holder, std::uintptr_t eventHolder,
                               std::uintptr_t native, std::uintptr_t first,
                               std::uintptr_t second) {
    return gen == current && owner.Slot(gen) == 1 && holder && holder == eventHolder &&
           native && native == first && second && second != native;
}

// Record only flags injected by this mod for the exact active capture.
// Duplicate starts must not forget an injected bit; capture replacement or
// a scene rebuild must not clear a flag belonging to another capture.
struct DemoShield {
    std::uintptr_t capture = 0;
    unsigned generation = 0;
    constexpr bool Owns(unsigned gen, std::uintptr_t sensor) const {
        return capture && capture == sensor && generation == gen;
    }
    constexpr void Begin(unsigned gen, std::uintptr_t sensor) { capture = sensor; generation = gen; }
    constexpr void Clear() { capture = 0; generation = 0; }
    constexpr bool Release(unsigned gen, std::uintptr_t sensor) {
        const bool owned = Owns(gen, sensor);
        Clear();
        return owned;
    }
};

// Only unambiguous mapped physical input is an ownership signal. A native
// start hook, not a proximity prompt, decides when to acquire this token.
constexpr PlayerContext TalkOwner(context::Ports ports, unsigned gen, unsigned buttons,
                                  bool firstConnected, bool secondConnected) {
    if (!ports.Distinct(gen) || !firstConnected || !secondConnected) return {{}, gen};
    return ports.Resolve(buttons == 1 ? ports.first : buttons == 2 ? ports.second : -1, gen);
}
enum class TalkRoute { Native, Owner, Blocked };
constexpr TalkRoute RouteTalk(PlayerContext owner, int savedPort, context::Ports ports,
                              unsigned gen, bool connected) {
    if (owner.generation != gen || owner.Slot(gen) == ownership::kUnknown) return TalkRoute::Native;
    return connected && ports.Distinct(gen) && ports.PortFor(owner, gen) == savedPort
        ? TalkRoute::Owner : TalkRoute::Blocked;
}
constexpr bool RecoveryDeferred(bool coop, bool terminal, bool selfDemo,
                                bool partnerDemo, bool transition) {
    return coop && terminal && (selfDemo || partnerDemo || transition);
}
constexpr bool CheckPolicy() {
    MoonLedger moons;
    const EventFrame p2{EventKind::Moon, {1, Source::Actor}, 7};
    const EventFrame p1{EventKind::Moon, {0, Source::Actor}, 7};
    if (!moons.Remember(1, p2, 7, true, true) ||
        moons.Remember(2, p1, 7, true, false) ||
        moons.Find(1, 7).Slot(7) != 1 || moons.Find(1, 8).Slot(8) != -1) return false;
    DemoShield shield;
    shield.Begin(7, 11);
    if (!shield.Owns(7, 11) || shield.Release(7, 12)) return false;
    const context::Ports ports{0, 1, 7};
    const auto owner = TalkOwner(ports, 7, 2, true, true);
    return owner.Slot(7) == 1 && RouteTalk(owner, 1, ports, 7, true) == TalkRoute::Owner &&
           RouteTalk(owner, 1, ports, 7, false) == TalkRoute::Blocked &&
           RecoveryDeferred(true, true, false, true, false) &&
           !RecoveryDeferred(false, true, false, true, false);
}
static_assert(CheckPolicy());
}
