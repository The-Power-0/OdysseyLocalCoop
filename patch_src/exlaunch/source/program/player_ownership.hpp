#pragma once
#include <cstdint>

namespace ocoop::ownership {

constexpr int kUnknown = -1;
constexpr int kSlotCount = 4;
constexpr bool ValidSlot(int slot) { return slot >= 0 && slot < kSlotCount; }

// These are transient, borrowed identities. The caller must resolve from a
// live native anchor on each event; never retain actor pointers across frames.
template<class Lookup>
int ResolveSlot(const void* actor, int count, Lookup lookup) {
    if (!actor || count < 0 || count > kSlotCount) return kUnknown;
    int match = kUnknown;
    for (int i = 0; i < count; ++i) {
        if (lookup(i) != actor) continue;
        if (match != kUnknown) return kUnknown; // ambiguous mapping
        match = i;
    }
    return match;
}

// Direct actor ownership wins; cap and active capture identities are only
// considered by event adapters that explicitly opt into those sender types.
struct ActorIdentity {
    const void* actor = nullptr;
    const void* cap = nullptr;
    const void* capture = nullptr;
};
enum class Source { Unknown, Actor, Cap, Capture, Controller, Proximity };
struct Owner {
    int slot = kUnknown;
    Source source = Source::Unknown;
};
template<class Lookup>
Owner ResolveRelated(const void* sender, int count, Lookup lookup) {
    if (!sender || count < 0 || count > kSlotCount) return {};
    Owner direct{};
    Owner related{};
    bool ambiguousRelated = false;
    for (int i = 0; i < count; ++i) {
        const ActorIdentity id = lookup(i);
        if (!id.actor) continue;
        if (id.actor == sender) {
            if (direct.slot != kUnknown) return {};
            direct = {i, Source::Actor};
        }
        const Source source = id.cap == sender ? Source::Cap :
                              id.capture == sender ? Source::Capture : Source::Unknown;
        if (source == Source::Unknown) continue;
        if (related.slot != kUnknown && related.slot != i) ambiguousRelated = true;
        else related = {i, source};
    }
    if (direct.slot != kUnknown) return direct;
    return ambiguousRelated ? Owner{} : related;
}

// Semantic event ownership is independent of the native query redirect.
// A Moon or capture can have a known initiator without redirecting any native
// P1 queries. Only an explicitly reviewed hook may install a QueryScope.
enum class EventKind { None, Pipe, Painting, Moon, Capture, CaptureEnd, Door, Boss, Cinematic, Shop, Wardrobe, Map, Transition, Carry, Talk };
struct EventFrame {
    EventKind kind = EventKind::None;
    Owner owner{};
    unsigned generation = 0;
};
constexpr Owner DirectOwner(int slot) {
    return ValidSlot(slot) ? Owner{slot, Source::Actor} : Owner{};
}
constexpr int AcceptedSlot(const EventFrame& event, unsigned generation, bool accepted) {
    return accepted && event.generation == generation && ValidSlot(event.owner.slot)
        ? event.owner.slot : kUnknown;
}
class EventScope {
public:
    EventScope(EventFrame& current, const unsigned& generation, EventKind kind, Owner owner)
        : current_(current), generation_(generation), previous_(current),
          entered_(generation) {
        current_ = {kind, owner, generation};
    }
    EventScope(EventFrame& current, const unsigned& generation, EventFrame event)
        : current_(current), generation_(generation), previous_(current), entered_(generation) {
        current_ = event.generation == generation ? event : EventFrame{event.kind, {}, generation};
    }
    ~EventScope() {
        if (generation_ == entered_) current_ = previous_;
    }
    EventScope(const EventScope&) = delete;
    EventScope& operator=(const EventScope&) = delete;
private:
    EventFrame& current_;
    const unsigned& generation_;
    EventFrame previous_;
    unsigned entered_;
};

// Only known stack-frame entry shapes are candidates for the experimental
// door adapter. This is a guard, not proof of the entire function's ABI.
constexpr bool CandidateDoorEntry(std::uint32_t instruction) {
    return (instruction & 0xffc003e0u) == 0xa98003e0u ||
           (instruction & 0xff8003ffu) == 0xd10003ffu;
}
constexpr bool RouteDoor(bool enabled, bool bind, Owner owner) {
    return enabled && bind && owner.source == Source::Actor && owner.slot == 1;
}

struct QueryFrame {
    const void* holder = nullptr;
    int slot = kUnknown;
    bool bypass = false;
    const void** observedHolder = nullptr;
    unsigned generation = 0;
};

// A scene boundary invalidates even an outer scope still on the call stack.
inline void Invalidate(QueryFrame& current) {
    const unsigned next = current.generation + 1;
    current = {};
    current.generation = next;
}

// Scene-local values used by synchronous native callbacks. They become
// inaccessible immediately after a generation change, even before unwinding.
template<class T>
struct GenerationValue {
    T value{};
    unsigned generation = 0;
    T Get(unsigned currentGeneration) const {
        return generation == currentGeneration ? value : T{};
    }
};
template<class T>
class GenerationScope {
public:
    GenerationScope(GenerationValue<T>& current, const unsigned& generation, T value)
        : current_(current), generation_(generation), previous_(current), entered_(generation) {
        current_ = {value, generation};
    }
    ~GenerationScope() {
        if (generation_ == entered_) current_ = previous_;
    }
    GenerationScope(const GenerationScope&) = delete;
    GenerationScope& operator=(const GenerationScope&) = delete;
private:
    GenerationValue<T>& current_;
    const unsigned& generation_;
    GenerationValue<T> previous_;
    unsigned entered_;
};

enum class Availability { Missing, Uninitialized, Active, Down };
constexpr Availability Classify(bool registered, bool initialized, bool down) {
    return !registered ? Availability::Missing : down ? Availability::Down :
        !initialized ? Availability::Uninitialized : Availability::Active;
}

class QueryScope {
public:
    QueryScope(QueryFrame& current, QueryFrame next)
        : current_(current), previous_(current) {
        next.generation = current.generation;
        current_ = next;
    }
    ~QueryScope() {
        if (current_.generation == previous_.generation) current_ = previous_;
    }
    QueryScope(const QueryScope&) = delete;
    QueryScope& operator=(const QueryScope&) = delete;
private:
    QueryFrame& current_;
    QueryFrame previous_;
};

// Native explicit nonzero lookups are never rewritten. A known owner applies
// only to its exact holder; unknown/solo/unrelated queries remain native.
inline int Select(const QueryFrame& frame, const void* holder, int nativeSlot) {
    if (frame.observedHolder && holder && nativeSlot == 0)
        *frame.observedHolder = holder;
    if (frame.bypass || !holder || frame.holder != holder ||
        nativeSlot != 0 || !ValidSlot(frame.slot))
        return nativeSlot;
    return frame.slot;
}

} // namespace ocoop::ownership
