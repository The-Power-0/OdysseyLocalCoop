#pragma once
#include "program/player_context.hpp"
#include <cstddef>

namespace ocoop::air_bubble {

// The deferred award retains only the item key and a value-only context.
template<std::size_t Capacity>
class PendingPickups {
    static_assert(Capacity > 0);
    struct Entry {
        const void* item = nullptr;
        context::PlayerContext collector{};
    };
    Entry entries_[Capacity]{};

public:
    void Forget(const void* item, unsigned generation) {
        for (auto& entry : entries_)
            if (item && entry.item == item && entry.collector.generation == generation)
                entry = {};
    }

    // Accepted native nerve transition can be shared even with unknown owner.
    bool RememberAccepted(const void* item, context::PlayerContext collector) {
        if (!item) return false;
        Forget(item, collector.generation);
        for (auto& entry : entries_) {
            if (!entry.item || entry.collector.generation != collector.generation) {
                entry = {item, collector};
                return true;
            }
        }
        return false;
    }
    bool Remember(const void* item, context::PlayerContext collector) {
        return ownership::ValidSlot(collector.owner.slot) && RememberAccepted(item, collector);
    }
    bool Remember(const void* item, int slot, unsigned generation) {
        return Remember(item, {ownership::DirectOwner(slot), generation});
    }

    context::PlayerContext TakeContext(const void* item, unsigned generation, bool* accepted = nullptr) {
        if (accepted) *accepted = false;
        for (auto& entry : entries_) {
            if (item && entry.item == item && entry.collector.generation == generation) {
                const auto collector = entry.collector;
                entry = {};
                if (accepted) *accepted = true;
                return collector;
            }
        }
        // An outstanding old-scene award must remain stale even if the
        // actor address is reused and the new scene is solo.
        for (auto& entry : entries_)
            if (item && entry.item == item) {
                const auto collector = entry.collector;
                entry = {};
                return collector;
            }
        return {{}, generation};
    }
    int Take(const void* item, unsigned generation) {
        return TakeContext(item, generation).Slot(generation);
    }
};

} // namespace ocoop::air_bubble
