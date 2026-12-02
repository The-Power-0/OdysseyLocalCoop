#pragma once

namespace ocoop::health {
class PickupScope {
public:
    PickupScope(const void*& slot, const void* item) : mSlot(slot), mPrevious(slot) {
        mSlot = item;
    }
    ~PickupScope() { mSlot = mPrevious; }
    PickupScope(const PickupScope&) = delete;
    PickupScope& operator=(const PickupScope&) = delete;

private:
    const void*& mSlot;
    const void* mPrevious;
};

constexpr int BonusHearts = 3;

constexpr bool IsLastHeart(int hp) { return hp == 1; }
constexpr bool IsDown(int hp, bool terminal) { return hp == 0 || terminal; }
constexpr int AfterHit(int hp) { return hp > 0 ? hp - 1 : 0; }
constexpr int AfterHeart(int hp, int maximum) {
    return hp > 0 && hp < maximum ? hp + 1 : hp;
}
constexpr int MaxAfterHit(int hp, int normal, int maximum) {
    return hp <= normal ? normal : maximum;
}
}
