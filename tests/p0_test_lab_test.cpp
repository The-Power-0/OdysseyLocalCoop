#include "program/p0_test_lab.hpp"
#include <cassert>
using ocoop::p0lab::Menu;
using ocoop::p0lab::Command;
using ocoop::p0lab::Apply;

int main() {
    static_assert(ocoop::p0lab::UsesAnchor(0));
    static_assert(ocoop::p0lab::UsesAnchor(3));
    static_assert(!ocoop::p0lab::UsesAnchor(ocoop::p0lab::kContextCheck));
    static_assert(!ocoop::p0lab::UsesAnchor(ocoop::p0lab::kReloadCheck));
    static_assert(!ocoop::p0lab::UsesAnchor(999));
    Menu m{};
    assert(m.selected == 0 && m.visible && !m.armed);
    assert(!Apply(m, Command::Confirm).execute && m.armed);
    assert(Apply(m, Command::Confirm).execute && !m.armed);
    Apply(m, Command::Next); assert(m.selected == 1 && !m.armed);
    Apply(m, Command::Next); Apply(m, Command::Next); Apply(m, Command::Next);
    assert(m.selected == ocoop::p0lab::kContextCheck);
    assert(!Apply(m, Command::Confirm).execute);
    assert(Apply(m, Command::Confirm).execute);
    Apply(m, Command::Next);
    assert(m.selected == ocoop::p0lab::kReloadCheck);
    assert(!Apply(m, Command::Confirm).execute);
    assert(Apply(m, Command::Confirm).execute);
    Apply(m, Command::Next);
    assert(m.selected == ocoop::p0lab::kTransitionCheck);
    assert(!Apply(m, Command::Confirm).execute);
    assert(Apply(m, Command::Confirm).execute);
    Apply(m, Command::Next);
    assert(m.selected == ocoop::p0lab::kInteractionCheck);
    assert(!Apply(m, Command::Confirm).execute);
    assert(Apply(m, Command::Confirm).execute);
    Apply(m, Command::Next);
    assert(m.selected == ocoop::p0lab::kMetroCheck);
    assert(!ocoop::p0lab::UsesAnchor(m.selected));
    assert(!Apply(m, Command::Confirm).execute);
    assert(Apply(m, Command::Confirm).execute);
    Apply(m, Command::Next);
    assert(m.selected == 0); // wrap
    using ocoop::p0lab::ReloadReady;
    assert(ReloadReady(1, 1, true, true, true, false));
    assert(!ReloadReady(1, 2, true, true, true, false));
    assert(!ReloadReady(1, 1, false, true, true, false));
    assert(!ReloadReady(1, 1, true, false, true, false));
    assert(!ReloadReady(1, 1, true, true, false, false));
    assert(!ReloadReady(1, 1, true, true, true, true));
    Apply(m, Command::Confirm); assert(m.armed);
    Apply(m, Command::Toggle); assert(!m.visible && !m.armed);
    assert(!Apply(m, Command::Confirm).execute);
    assert(m.selected == 0);
    Apply(m, Command::Toggle); assert(m.visible && !m.armed);
    assert(!Apply(m, Command::Confirm).execute);
    assert(Apply(m, Command::Confirm).execute);
    return 0;
}
