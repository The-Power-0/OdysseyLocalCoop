#include "program/wardrobe_policy.hpp"
#include <cassert>
#include <cstring>
using namespace ocoop::wardrobe;

int main() {
    Outfit p1{}, p2{};
    assert(p1.body.Assign("Mario") && p1.hat.Assign("Mario"));
    assert(p2.body.Assign("MarioColorLuigi") && p2.hat.Assign("MarioColorLuigi"));
    Context one{7, 0, 0, 0}, two{7, 0, 1, 1};
    Session menu;
    Ticket a{}, b{};
    assert(!menu.Begin({7,-1,1,1}, MenuKind::Shop, p2, b));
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
    auto switched = changed; switched.saveSlot++;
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
    return 0;
}
