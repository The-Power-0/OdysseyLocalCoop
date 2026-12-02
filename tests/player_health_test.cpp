#include "program/player_health.hpp"
#include <initializer_list>
#include <cassert>
using namespace ocoop::health;
int main() {
    for (int target : {0, 1}) {
        int hp[] = {1, 6};
        assert(IsLastHeart(hp[target]) == (target == 0));
        hp[target] = AfterHit(hp[target]);
        assert(IsDown(hp[0], false) == (target == 0));
        assert(!IsDown(hp[1], false));
        assert(hp[1] == (target == 1 ? 5 : 6));
        assert(hp[0] == (target == 0 ? 0 : 1));
    }
    assert(IsDown(6, true));
    int itemA = 1, itemB = 2;
    const void* active = nullptr;
    {
        PickupScope p2(active, &itemA);
        assert(active == &itemA);
        {
            PickupScope p1(active, nullptr);
            assert(!active);
            PickupScope nested(active, &itemB);
            assert(active == &itemB);
        }
        assert(active == &itemA);
    }
    assert(!active);
    for (int normal : {3, 6}) {
        const int bonus = normal + BonusHearts;
        int maximum = bonus;
        for (int hp = bonus; hp > 0; --hp) {
            assert(AfterHit(hp) == hp - 1);
            maximum = MaxAfterHit(AfterHit(hp), normal, maximum);
            assert(maximum == (hp - 1 > normal ? bonus : normal));
        }
        assert(AfterHeart(0, normal) == 0);
        assert(AfterHeart(normal, normal) == normal);
        assert(AfterHeart(1, normal) == 2);
        assert(AfterHeart(bonus - 1, bonus) == bonus);
    }
}
