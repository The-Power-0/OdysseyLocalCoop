#pragma once
#include "wardrobe_policy.hpp"
#include <cstddef>

namespace ocoop::wardrobe {
struct Journal {
    std::uint64_t key = 0;
    std::uint32_t sequence = 0;
    std::uint32_t checksum = 0;
    Outfit outfit{};
    std::uint32_t Hash() const {
        const auto* bytes = reinterpret_cast<const unsigned char*>(this);
        std::uint32_t hash = 2166136261u;
        for (std::size_t i = 0; i < sizeof(*this); ++i) {
            if (i >= offsetof(Journal, checksum) && i < offsetof(Journal, outfit)) continue;
            hash = (hash ^ bytes[i]) * 16777619u;
        }
        return hash;
    }
    bool Valid(std::uint64_t expected) const {
        Name name;
        return key && key == expected && sequence && Hash() == checksum &&
               name.Assign(outfit.body.text) && name.Assign(outfit.hat.text);
    }
};
static_assert(sizeof(Journal) == 144);
}
