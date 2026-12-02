#pragma once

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
