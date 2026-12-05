#pragma once

#include <cstdint>

namespace ocoop::wardrobe {

// Policy only. Native adapters supply verified save slot, actor identity,
// inventory checks and menu lifecycle. Never infer these from controller port.
constexpr int kUnknown = -1;
// Validate the actual Closet::control -> request-icon direct call edge
// before installing any actor-specific experiment. Both B and BL use imm26.
constexpr std::uintptr_t DirectBranchTarget(std::uint32_t insn, std::uintptr_t pc) {
    if ((insn & 0x7c000000u) != 0x14000000u) return 0;
    const std::int64_t imm = insn & 0x03ffffffu;
    const std::int64_t signedImm = imm >= 0x02000000 ? imm - 0x04000000 : imm;
    const auto target = static_cast<std::int64_t>(pc) + 4 * signedImm;
    return target > 0 ? static_cast<std::uintptr_t>(target) : 0;
}
constexpr bool BranchTargets(std::uint32_t insn, std::uintptr_t pc, std::uintptr_t target) {
    return target != 0 && DirectBranchTarget(insn, pc) == target;
}
constexpr bool IsDirectCall(std::uint32_t insn) {
    return (insn & 0xfc000000u) == 0x94000000u;
}
constexpr bool IsReturn(std::uint32_t insn) {
    return (insn & 0xfffffc1fu) == 0xd65f0000u;
}
constexpr bool SelectP2Open(bool enabled, bool twoPlayer, bool p1Press,
                            bool p2Press, bool nearerP2, bool validHolder) {
    return enabled && twoPlayer && !p1Press && p2Press && nearerP2 && validHolder;
}
constexpr unsigned kNameCapacity = 64;
enum class MenuKind { Closet, Shop };
enum class Part { Body, Hat };
struct Name {
    char text[kNameCapacity]{};
    bool Assign(const char* input) {
        if (!input) return false;
        unsigned n = 0;
        for (; n < kNameCapacity; ++n) {
            const char c = input[n];
            if (!c) break;
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '_')) return false;
        }
        if (n == 0 || n == kNameCapacity) return false;
        for (unsigned i = 0; i < n; ++i) text[i] = input[i];
        for (unsigned i = n; i < kNameCapacity; ++i) text[i] = 0;
        return true;
    }
    bool Present() const { return text[0] != 0; }
};
struct Outfit { Name body{}, hat{}; };
struct Context {
    unsigned generation = 0;
    std::int64_t saveKey = 0;
    int player = kUnknown;
    int controller = kUnknown;
};
constexpr bool Valid(const Context& c) {
    return c.saveKey != 0 && (c.player == 0 || c.player == 1) && c.controller >= 0;
}
constexpr bool Same(const Context& a, const Context& b) {
    return a.generation == b.generation && a.saveKey == b.saveKey &&
           a.player == b.player && a.controller == b.controller;
}
struct Ticket { Context owner{}; std::uint64_t sequence = 0; };

class Session {
public:
    bool Begin(Context owner, MenuKind kind, const Outfit& current, Ticket& ticket) {
        if (active_ || !Valid(owner) || sequence_ == UINT64_MAX) return false;
        ticket_ = {owner, ++sequence_};
        kind_ = kind;
        equipped_ = current;
        preview_ = current;
        active_ = true;
        ticket = ticket_;
        return true;
    }
    bool Owns(const Ticket& ticket, const Context& current) const {
        return active_ && ticket.sequence == ticket_.sequence &&
            Same(ticket.owner, ticket_.owner) && Same(current, ticket_.owner);
    }
    // Native inventory/availability verification is mandatory. A preview is
    // only staged state; it must never debit coins or modify native save data.
    bool Preview(const Ticket& ticket, const Context& current, Part part,
                 const char* name, bool available) {
        if (!Owns(ticket, current) || !available) return false;
        return Select(preview_, part).Assign(name);
    }
    // Called after native acceptance and an independently verified ownership
    // check. A shop purchase without equip leaves the outfit unchanged.
    bool Accept(const Ticket& ticket, const Context& current, Part part,
                const char* name, bool nativeAccepted, bool owned, bool equip) {
        if (!Owns(ticket, current) || !nativeAccepted || !owned) return false;
        Name validated;
        if (!validated.Assign(name)) return false;
        if (equip) Select(equipped_, part) = validated;
        preview_ = equipped_;
        return true;
    }
    bool Close(const Ticket& ticket, const Context& current, Outfit& result) {
        if (!Owns(ticket, current)) return false;
        result = equipped_;
        Invalidate();
        return true;
    }
    void Invalidate() {
        active_ = false;
        ticket_ = {};
        equipped_ = {};
        preview_ = {};
    }
    void Observe(const Context& current) {
        if (active_ && !Same(current, ticket_.owner)) Invalidate();
    }
    bool Active() const { return active_; }
    MenuKind Kind() const { return kind_; }
    const Outfit& PreviewOutfit() const { return preview_; }
    const Outfit& Equipped() const { return equipped_; }
private:
    static Name& Select(Outfit& outfit, Part part) {
        return part == Part::Body ? outfit.body : outfit.hat;
    }
    bool active_ = false;
    std::uint64_t sequence_ = 0;
    Ticket ticket_{};
    MenuKind kind_ = MenuKind::Closet;
    Outfit equipped_{}, preview_{};
};

// Bounded in-memory record table for a verified save identity. No implicit
// eviction (which could discard a different save's appearance), and no file
// writes here. A native adapter must verify inventory again before applying.
class SaveOutfits {
public:
    static constexpr unsigned kCapacity = 16;
    const Outfit* Find(std::int64_t key) const {
        if (!key) return nullptr;
        for (const auto& row : rows_) if (row.key == key) return &row.outfit;
        return nullptr;
    }
    bool Put(std::int64_t key, const Outfit& outfit) {
        if (!key || !ValidPart(outfit.body) || !ValidPart(outfit.hat)) return false;
        Row* free = nullptr;
        for (auto& row : rows_) {
            if (row.key == key) { row.outfit = outfit; return true; }
            if (!row.key && !free) free = &row;
        }
        if (!free) return false;
        *free = {key, outfit};
        return true;
    }
    bool Erase(std::int64_t key) {
        if (!key) return false;
        for (auto& row : rows_) if (row.key == key) { row = {}; return true; }
        return false;
    }
private:
    static bool ValidPart(const Name& part) {
        // Empty means inherit default, not an archive name.
        if (!part.Present()) return true;
        Name copy;
        return copy.Assign(part.text);
    }
    struct Row { std::int64_t key = 0; Outfit outfit{}; };
    Row rows_[kCapacity]{};
};

// Reserve separate budgets by signal type, and sample each distinct callsite
// rather than exhaust a global budget on one held stick or repeated layout.
template<unsigned Capacity, unsigned Samples = 2>
class TraceBudget {
public:
    bool Allow(std::uint64_t key) {
        for (auto& entry : entries_) {
            if (entry.used && entry.key == key) {
                if (entry.count >= Samples) return false;
                ++entry.count;
                return true;
            }
        }
        for (auto& entry : entries_) {
            if (!entry.used) { entry = {key, 1, true}; return true; }
        }
        return false;
    }
    void Reset() { for (auto& entry : entries_) entry = {}; }
private:
    struct Entry { std::uint64_t key = 0; unsigned count = 0; bool used = false; };
    Entry entries_[Capacity]{};
};

} // namespace ocoop::wardrobe
