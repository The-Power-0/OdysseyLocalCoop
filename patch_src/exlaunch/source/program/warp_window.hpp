#pragma once

namespace ocoop::warp {
struct JoinWindow {
    unsigned remaining = 45;

    constexpr void Join() {
        if (remaining) remaining = 1;
    }
    constexpr bool TickEntrance() {
        return remaining && --remaining == 0;
    }
};

constexpr bool CheckJoinWindow() {
    JoinWindow timed;
    for (unsigned frame = 1; frame < 45; ++frame)
        if (timed.TickEntrance()) return false;
    if (!timed.TickEntrance() || timed.TickEntrance()) return false;
    JoinWindow together;
    together.Join();
    if (!together.TickEntrance()) return false;
    together.Join();
    return !together.TickEntrance();
}
static_assert(CheckJoinWindow());
}
