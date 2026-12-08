#pragma once
#include <cstdint>

namespace ocoop::motion {
using Bits = std::uint64_t;
constexpr Bits L3 = 1ull << 4, R3 = 1ull << 5;
constexpr Bits Left = 1ull << 12, Up = 1ull << 13, Right = 1ull << 14, Down = 1ull << 15;
constexpr Bits Directions = Left | Up | Right | Down;
constexpr Bits Toggle = L3 | R3;
// SEAD port 0 is reserved; native players 1/2 have game ports 1/2,
// while SDK FullKey Npad ids are 0/1. Do not conflate the two namespaces.
constexpr bool StandardPorts(int first, int second, bool solo) {
    return first == 1 && (solo || second == 2);
}
constexpr int FullKeySlot(std::uint32_t handle) {
    const unsigned id = (handle >> 8) & 0xffu;
    return (handle & 0xffu) == 3 && id < 2 ? static_cast<int>(id) : -1;
}
enum class Gesture { None, Shake, Upward, Downward, Spin, Homing };
struct Input {
    Bits forwarded{};
    Gesture gesture{};
    bool changed{};
};
struct State {
    bool enabled = false;
    bool armed = false;
    bool chord = false;
    bool toggled = false;
    std::uint64_t chordStart = 0, nextShake = 0, gestureStart = 0;
    Bits previous = 0;
    Gesture gesture = Gesture::None;

    void Suspend() {
        armed = chord = toggled = false;
        previous = 0;
        nextShake = 0;
        gesture = Gesture::None;
    }
    Input Update(Bits raw, std::uint64_t ms, bool allowed, bool sensorReady) {
        Input out{raw};
        if (!allowed || !sensorReady) {
            Suspend();
            return out;
        }
        // A held gesture or toggle must be released after entering gameplay.
        if (!armed) {
            if (!(raw & (Directions | Toggle))) armed = true;
            return out;
        }
        const Bits edges = raw & ~previous;
        previous = raw;
        if ((raw & Toggle) == Toggle) {
            out.forwarded &= ~Toggle;
            gesture = Gesture::None;
            if (!chord) {
                chord = true;
                chordStart = ms;
            }
            if (!toggled && ms - chordStart >= 2000) {
                enabled = !enabled;
                out.changed = toggled = true;
            }
            return out;
        }
        if (chord) {
            out.forwarded &= ~Toggle;
            if (raw & Toggle) return out;
            chord = toggled = false;
            return out;
        }
        if (!enabled) return out;
        // Preserve native downward/rightward shortcuts via the R3 modifier.
        if (raw & R3) {
            if (raw & (Down | Right)) out.forwarded &= ~R3;
            gesture = Gesture::None;
            nextShake = 0;
            return out;
        }
        out.forwarded &= ~(Directions | L3);
        Gesture next = Gesture::None;
        const Bits direction = edges & Directions;
        if (direction == Up) next = Gesture::Upward;
        else if (direction == Down) next = Gesture::Downward;
        else if (direction == Left) next = Gesture::Spin;
        else if (direction == Right) next = Gesture::Homing;
        else if (!(raw & Directions) && (raw & L3) &&
                 (!nextShake || ms >= nextShake)) {
            next = Gesture::Shake;
            nextShake = ms + 180;
        }
        if (!(raw & L3)) nextShake = 0;
        if (next != Gesture::None) {
            gesture = next;
            gestureStart = ms;
            out.gesture = next;
        }
        return out;
    }
};
struct Sample {
    std::uint64_t delta, sequence;
    float accel[3], angular[3], angle[3], direction[9];
    std::uint32_t attributes, reserved;
};
static_assert(sizeof(Sample) == 0x60);

// Add a short directional impulse to native sensor data instead of replacing
// its pose, timestamps or resting gravity. History uses the native sample age.
inline bool Apply(Sample& sample, Gesture g, unsigned ageMs) {
    if (g == Gesture::None || ageMs >= 100 || !(sample.attributes & 1)) return false;
    const float strength = ageMs < 55 ? 4.0f : -2.0f;
    switch (g) {
        case Gesture::Upward: sample.accel[1] += strength; break;
        case Gesture::Downward: sample.accel[1] -= strength; break;
        case Gesture::Spin:
            sample.accel[0] += strength;
            sample.angular[2] += strength * 0.45f;
            break;
        case Gesture::Homing:
        case Gesture::Shake:
            sample.accel[1] += ((ageMs / 20) & 1) ? -4.0f : 4.0f;
            sample.angular[2] += ((ageMs / 20) & 1) ? -1.2f : 1.2f;
            break;
        default: return false;
    }
    return true;
}
} // namespace ocoop::motion
