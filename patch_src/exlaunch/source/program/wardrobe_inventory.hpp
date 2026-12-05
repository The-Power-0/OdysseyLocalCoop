#pragma once
#include <cstddef>
#include <cstdint>
#include "wardrobe_policy.hpp"

namespace ocoop::wardrobe {
// The four native isHave*(holder, name) wrappers load the active file and
// its typed name list, then tail-call the same GameDataFile::isBuyItem.
// Refuse isolated matches or multiple candidate families.
struct OwnedLists {
    unsigned cap = 0;
    unsigned body = 0;
    std::uintptr_t membership = 0;
};
inline OwnedLists FindOwnedLists(const std::uint32_t* text, std::size_t words,
                                 std::uintptr_t base, unsigned fileField) {
    OwnedLists result{};
    for (std::size_t i = 0; i + 12 <= words; ++i) {
        const auto loadFile = 0xf9400000u | ((fileField / 8) << 10); // ldr x0,[x0,#file]
        if ((text[i] & ~31u) != loadFile) continue;
        unsigned fields[4]{};
        std::uintptr_t target = 0;
        std::size_t at = i;
        unsigned matched = 0;
        for (unsigned n = 0; n < 4 && at + 3 <= words; ++n) {
            const auto reg = text[at] & 31u;
            if ((text[at] & ~31u) != loadFile || reg > 17 || reg == 1 || reg == 2) break;
            ++at;
            if ((text[at] & 0xffc003ffu) != (0xf9400002u | (reg << 5))) break;
            fields[n] = ((text[at++] >> 10) & 0xfffu) * 8;
            if (reg && (at >= words || text[at++] != (0xaa0003e0u | (reg << 16)))) break;
            if (at >= words || (text[at] & 0xfc000000u) != 0x14000000u) break;
            const auto branch = DirectBranchTarget(text[at], base + at*4);
            if (branch < base || branch - base >= words*4 || (n && branch != target)) break;
            target = branch;
            ++at;
            ++matched;
            while (at < words && text[at] == 0xd503201fu && at % 4) ++at;
        }
        if (matched != 4 || fields[1] < 0x100 || fields[1] > 0x850 || fields[0] != fields[1]+8 ||
            fields[2] != fields[1]+16 || fields[3] != fields[1]+24) continue;
        if (result.membership) return {};
        result = {fields[1], fields[0], target};
    }
    return result;
}
}
