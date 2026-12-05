#include "program/wardrobe_policy.hpp"
#include "program/wardrobe_inventory.hpp"
#include <array>
#include <cassert>
#include <cstring>
using namespace ocoop::wardrobe;

int main() {
    std::array<uint32_t, 64> code{};
    auto family = [&](unsigned start, unsigned reg) {
        const unsigned fields[] = {0x708, 0x700, 0x710, 0x718};
        for (auto field : fields) {
            code[start++] = 0xf9401000u | reg;
            code[start++] = 0xf9400002u | (reg << 5) | ((field/8) << 10);
            if (reg) code[start++] = 0xaa0003e0u | (reg << 16);
            code[start] = 0x14000000u | (63-start);
            ++start;
        }
    };
    auto resolve = [&] { return FindOwnedLists(code.data(), code.size(), 0x1000, 0x20); };
    family(0, 0);
    assert(resolve().cap == 0x700 && resolve().body == 0x708 && resolve().membership == 0x10fc);
    assert(!FindOwnedLists(code.data(), 11, 0x1000, 0x20).membership);
    family(16, 8);
    assert(!resolve().membership);
    code[2] = 0;
    assert(resolve().cap == 0x700);
    code[31] ^= 1;
    assert(!resolve().membership);
    Outfit p1{}, p2{};
    assert(p1.body.Assign("Mario") && p1.hat.Assign("Mario"));
    assert(p2.body.Assign("MarioColorLuigi") && p2.hat.Assign("MarioColorLuigi"));
    Context one{7, 0x100000001LL, 0, 0}, two{7, 0x100000001LL, 1, 1};
    Session menu;
    Ticket a{}, b{};
    assert(!menu.Begin({7,0,1,1}, MenuKind::Shop, p2, b));
    assert(menu.Begin(two, MenuKind::Shop, p2, b));
    assert(!menu.Begin(one, MenuKind::Closet, p1, a));
    assert(!menu.Preview(b, one, Part::Body, "MarioBuilder", true));
    assert(!menu.Preview(b, two, Part::Body, "MarioBuilder", false));
    assert(!menu.Preview(b, two, Part::Body, "../bad", true));
    assert(menu.Preview(b, two, Part::Body, "MarioBuilder", true));
    assert(!std::strcmp(menu.Equipped().body.text, "MarioColorLuigi"));
    assert(!menu.Accept(b, two, Part::Body, "MarioBuilder", false, true, true));
    assert(!menu.Accept(b, two, Part::Body, "MarioBuilder", true, false, true));
    assert(menu.Accept(b, two, Part::Body, "MarioBuilder", true, true, false));
    assert(!std::strcmp(menu.Equipped().body.text, "MarioColorLuigi"));
    assert(menu.Accept(b, two, Part::Body, "MarioBuilder", true, true, true));
    assert(menu.Accept(b, two, Part::Hat, "Mario", true, true, true));
    assert(!menu.Close(b, one, p1));
    assert(menu.Close(b, two, p2));
    assert(!std::strcmp(p2.body.text, "MarioBuilder"));
    assert(!std::strcmp(p2.hat.text, "Mario"));
    assert(!std::strcmp(p1.body.text, "Mario"));
    assert(menu.Begin(one, MenuKind::Closet, p1, a));
    assert(!menu.Accept(b, two, Part::Hat, "MarioBuilder", true, true, true));
    assert(menu.Preview(a, one, Part::Hat, "MarioBuilder", true));
    // Closing without accepting preview preserves the equipped outfit.
    assert(menu.Close(a, one, p1));
    assert(!std::strcmp(p1.hat.text, "Mario"));
    assert(menu.Begin(two, MenuKind::Closet, p2, b));
    auto stale = b;
    auto changed = two; changed.generation++;
    menu.Observe(changed);
    assert(!menu.Active());
    assert(!menu.Accept(stale, changed, Part::Body, "Mario", true, true, true));
    assert(menu.Begin(changed, MenuKind::Closet, p2, b));
    assert(!menu.Close(stale, changed, p2));
    auto switched = changed; switched.saveKey++;
    menu.Observe(switched);
    assert(!menu.Active());
    assert(menu.Begin(switched, MenuKind::Shop, p2, b));
    switched.controller = 2;
    menu.Observe(switched);
    assert(!menu.Active());
    char longName[65];
    std::memset(longName, 'A', 64); longName[64]=0;
    Name n{};
    assert(!n.Assign(longName));
    assert(!n.Assign(""));
    assert(!n.Assign(nullptr));
    assert(n.Assign("Mario"));
    assert(!n.Assign("Mario/Bad"));
    assert(!std::strcmp(n.text, "Mario"));
    SaveOutfits saved;
    assert(!saved.Put(0, p2));
    assert(saved.Put(0x100000001LL, p2));
    assert(saved.Put(1, p1)); // distinct 64-bit keys, same low bits
    assert(!std::strcmp(saved.Find(0x100000001LL)->body.text, "MarioBuilder"));
    assert(!std::strcmp(saved.Find(1)->body.text, "Mario"));
    assert(!saved.Find(2));
    Outfit corrupt = p1;
    corrupt.body.text[0] = '/';
    assert(!saved.Put(1, corrupt));
    assert(!std::strcmp(saved.Find(1)->body.text, "Mario"));
    for (int i=2; i<16; ++i) assert(saved.Put(i, p1));
    assert(!saved.Put(16, p1));
    assert(saved.Erase(1));
    assert(saved.Put(16, p1));
    assert(!saved.Find(1));
    assert(saved.Find(0x100000001LL));
    TraceBudget<2, 2> stickBudget;
    TraceBudget<2, 3> decideBudget;
    for (int i=0; i<500; ++i)
        assert(stickBudget.Allow(0x49d07c) == (i < 2));
    assert(stickBudget.Allow(0x1234));
    assert(!stickBudget.Allow(0x5678));
    assert(decideBudget.Allow(0x1234)); // stick flood cannot consume decide budget
    assert(decideBudget.Allow(0x1234));
    assert(decideBudget.Allow(0x1234));
    assert(!decideBudget.Allow(0x1234));
    assert(decideBudget.Allow(0x5678));
    stickBudget.Reset();
    assert(stickBudget.Allow(0x5678));
    assert(BranchTargets(0x94000004u, 0x1000, 0x1010));
    assert(BranchTargets(0x17fffffcu, 0x1010, 0x1000));
    assert(!BranchTargets(0x54000080u, 0x1000, 0x1010));
    assert(!BranchTargets(0x94000004u, 0x1000, 0x1020));
    assert(SelectP2Open(true, true, false, true, true, true));
    assert(!SelectP2Open(true, true, true, true, true, true));
    assert(!SelectP2Open(true, true, false, true, false, true));
    assert(!SelectP2Open(true, true, false, true, true, false));
    assert(!SelectP2Open(false, true, false, true, true, true));
    assert(!SelectP2Open(true, false, false, true, true, true));
    assert(DirectBranchTarget(0x94000004u, 0x1000) == 0x1010);
    assert(DirectBranchTarget(0x17fffffcu, 0x1010) == 0x1000);
    assert(DirectBranchTarget(0xd65f03c0u, 0x1000) == 0);
    assert(IsDirectCall(0x94000004u));
    assert(!IsDirectCall(0x14000004u));
    assert(IsReturn(0xd65f03c0u));
    assert(!IsReturn(0x94000004u));
    return 0;
}
