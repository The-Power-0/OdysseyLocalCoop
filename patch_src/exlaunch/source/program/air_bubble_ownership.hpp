#pragma once
#include "program/player_ownership.hpp"
#include <cstddef>

namespace ocoop::air_bubble {

// The bubble's native collect animation awards oxygen on a later update.
// Keep only its identity and the accepted slot, never a player/sensor pointer.
template<std::size_t Capacity>
class PendingPickups {
    static_assert(Capacity > 0);
    struct Entry {
        const void* item = nullptr;
        int slot = ownership::kUnknown;
        unsigned generation = 0;
    };
    Entry entries_[Capacity]{};

public:
    void Forget(const void* item, unsigned generation) {
        for (auto& entry : entries_)
            if (entry.item == item && entry.generation == generation)
                entry = {};
    }

    bool Remember(const void* item, int slot, unsigned generation) {
        if (!item || !ownership::ValidSlot(slot)) return false;
        Forget(item, generation);
        for (auto& entry : entries_) {
            if (!entry.item || entry.generation != generation) {
                entry = {item, slot, generation};
                return true;
            }
        }
        return false;
    }

    int Take(const void* item, unsigned generation) {
        for (auto& entry : entries_) {
            if (entry.item == item && entry.generation == generation) {
                const int slot = entry.slot;
                entry = {};
                return slot;
            }
        }
        return ownership::kUnknown;
    }
};

} // namespace ocoop::air_bubble
