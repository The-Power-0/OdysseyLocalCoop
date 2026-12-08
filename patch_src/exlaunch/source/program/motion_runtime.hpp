#pragma once
// Included once from main.cpp after lib.hpp. The game-specific gameplay gate
// feeds this adapter; no actor pointers are retained in the SDK callbacks.
#include "program/motion_assist.hpp"
#include "lib/reloc/reloc.hpp"

namespace motionassist {
using namespace ocoop::motion;
struct Pad {
    std::uint64_t sequence, buttons;
    std::int32_t sticks[4];
    std::uint32_t attributes, reserved;
};
static_assert(sizeof(Pad) == 0x28);
struct Lane {
    State state{};
    std::uint64_t lastPlay = 0, lastSensor = 0, lastNativePad = 0;
    unsigned padReports = 0, sensorReports = 0, gestureReports = 0, gateReports = 0, injectionReports = 0;
    bool lastAllowed = false, gateSeen = false;
    bool dirty = false;
};
static Lane lanes[2];
static std::atomic_flag lock = ATOMIC_FLAG_INIT;
static bool installed = false, loaded = false, sd = false;
static std::atomic<bool> sceneReady{false};
struct Guard {
    bool acquired = !lock.test_and_set(std::memory_order_acquire);
    ~Guard() { if (acquired) lock.clear(std::memory_order_release); }
};
static std::uint64_t Now() {
    std::uint64_t ticks, frequency;
    asm volatile("mrs %0, cntpct_el0" : "=r"(ticks));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    return frequency >= 1000 ? ticks / (frequency / 1000) : 0;
}
static bool Fresh(std::uint64_t now, std::uint64_t then, unsigned limit) {
    return then && now >= then && now - then < limit;
}
static bool MainCaller(std::uintptr_t caller) {
    return exl::util::GetMainModuleInfo().m_Text.InRange(caller);
}
static bool Allowed(const Lane& lane, std::uint64_t now) {
    return loaded && sceneReady.load(std::memory_order_acquire) && Fresh(now, lane.lastPlay, 70);
}
static void Suspend() {
    sceneReady.store(false, std::memory_order_release);
    Guard guard;
    if (!guard.acquired) return;
    for (auto& lane : lanes) {
        lane.lastPlay = lane.lastSensor = lane.lastNativePad = 0;
        lane.state.Suspend();
    }
}
static void Resume() { sceneReady.store(true, std::memory_order_release); }
static bool Process(Pad* out, int count, std::uint32_t id, bool nativeRead = true) {
    if (!installed || id >= 2 || !out || count <= 0 || count > 16) return false;
    Guard guard;
    if (!guard.acquired) return false;
    auto& lane = lanes[id];
    const auto now = Now();
    const bool active = Allowed(lane, now) && (out[0].attributes & 1u);
    if (nativeRead) lane.lastNativePad = now;
    if (lane.padReports < 4 && loaded && (out[0].buttons & (Directions | Toggle))) {
        ++lane.padReports;
        Logging.Log("[OCoop] Motion Assist pad P%u source=%s active=%d ready=%d connected=%d buttons=0x%lx",
                    id+1, nativeRead ? "native" : "poll", int(active),
                    int(Fresh(now, lane.lastSensor, 250)), int(out[0].attributes & 1u),
                    (unsigned long)(out[0].buttons & (Directions | Toggle)));
    }
    const auto result = lane.state.Update(out[0].buttons, now, active,
                                         Fresh(now, lane.lastSensor, 250));
    if (result.gesture != Gesture::None && lane.gestureReports++ < 12)
        Logging.Log("[OCoop] Motion Assist gesture P%u kind=%d", id+1, int(result.gesture));
    if (result.changed) {
        lane.dirty = true;
        // Report from the game thread when persisting the setting.
    }
    const Bits removed = out[0].buttons & ~result.forwarded;
    if (removed && active) {
        // Filter history as well as entry zero; never modify unrelated buttons.
        for (int i = 0; i < count; ++i) out[i].buttons &= ~removed;
    }
    return true;
}
HOOK_DEFINE_TRAMPOLINE(PadStates) {
    static int Callback(Pad* out, int count, const std::uint32_t& id) {
        const int n = Orig(out, count, id);
        if (n <= count && MainCaller((uintptr_t)__builtin_return_address(0)))
            Process(out, n, id);
        return n;
    }
};
HOOK_DEFINE_TRAMPOLINE(PadState) {
    static void Callback(Pad* out, const std::uint32_t& id) {
        Orig(out, id);
        if (MainCaller((uintptr_t)__builtin_return_address(0))) Process(out, 1, id);
    }
};
HOOK_DEFINE_TRAMPOLINE(SensorStates) {
    static int Callback(Sample* out, int count, const std::uint32_t& handle) {
        const int n = Orig(out, count, handle);
        const int id = FullKeySlot(handle);
        // Pro Controller only. Decode the SDK handle, not SEAD's port.
        if (!installed || id < 0 || !out ||
            n <= 0 || n > count || n > 16 ||
            !MainCaller((uintptr_t)__builtin_return_address(0))) return n;
        Guard guard;
        if (!guard.acquired) return n;
        auto& lane = lanes[id];
        const auto now = Now();
        if (loaded && lane.sensorReports < 3) {
            ++lane.sensorReports;
            Logging.Log("[OCoop] Motion Assist sensor P%d handle=0x%x count=%d connected=%d",
                        id+1, handle, n, int(out[0].attributes & 1u));
        }
        if (!(out[0].attributes & 1u)) {
            lane.lastSensor = 0;
            return n;
        }
        lane.lastSensor = now;
        if (!Allowed(lane, now) || !lane.state.enabled ||
            lane.state.gesture == Gesture::None || now < lane.state.gestureStart) return n;
        const auto elapsed = now - lane.state.gestureStart;
        if (elapsed >= 180) return n;
        // Native list is newest-first. Do not inject into samples older than
        // the triggering button, and keep sampling numbers unchanged.
        unsigned applied = 0;
        for (int i = 0; i < n; ++i) {
            const auto steps = out[0].sequence >= out[i].sequence
                ? out[0].sequence - out[i].sequence : 0;
            if (steps > 32) continue;
            const auto delta = out[i].delta;
            const auto stepMs = delta >= 1000000 && delta <= 20000000
                ? delta / 1000000 : 5;
            const auto old = steps * stepMs;
            if (elapsed >= old && Apply(out[i], lane.state.gesture, unsigned(elapsed - old))) ++applied;
        }
        if (applied && lane.injectionReports < 12) {
            ++lane.injectionReports;
            Logging.Log("[OCoop] Motion Assist inject P%d kind=%d samples=%u", id+1, int(lane.state.gesture), applied);
        }
        return n;
    }
};
static std::uintptr_t SdkFunction(const char* name) {
    using namespace exl::util;
    constexpr auto index = ModuleIndex::Sdk;
    if (!HasModule(index)) return 0;
    const auto* rt = exl::reloc::impl::GetModuleRuntime(index);
    if (!rt->hash_bucket || !rt->hash_chain || !rt->hash_nbucket_value ||
        !rt->dynsym || !rt->dynstr) return 0;
    const auto* sym = exl::reloc::GetSymbol(index, name);
    if (!sym || (sym->st_info & 0x0f) != 2 || sym->st_size < 20) return 0;
    const auto& info = GetModuleInfo(index);
    const auto address = info.m_Total.m_Start + sym->st_value;
    return info.m_Text.InRange(address) && info.m_Text.InRange(address + 19) ? address : 0;
}
static void Install() {
    const auto pad = SdkFunction("_ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKj");
    const auto one = SdkFunction("_ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKj");
    const auto sensor = SdkFunction("_ZN2nn3hid22GetSixAxisSensorStatesEPNS0_18SixAxisSensorStateEiRKNS0_19SixAxisSensorHandleE");
    if (!pad || !sensor || pad == sensor || (one && (one == sensor || one == pad))) {
        Logging.Log("[OCoop] Motion Assist unavailable: SDK symbols missing or aliased");
        return;
    }
    PadStates::InstallAtPtr(pad);
    if (one) PadState::InstallAtPtr(one);
    SensorStates::InstallAtPtr(sensor);
    installed = true;
    Logging.Log("[OCoop] Motion Assist SDK adapter installed (experimental)");
}
// Settings are controller-slot global, not part of the game's save. Each
// file is a checked four-byte record, so a bad read reverts to the INI default.
static const char* Path(unsigned id) {
    return id == 0 ? "motion:/OCoopMotionP1.bin" : "motion:/OCoopMotionP2.bin";
}
static bool Read(unsigned id, bool& enabled) {
    if (!sd) return false;
    nn::fs::FileHandle file{};
    if (nn::fs::OpenFile(&file, Path(id), nn::fs::OpenMode_Read)) return false;
    long size = 0;
    unsigned char record[4]{};
    const bool ok = !nn::fs::GetFileSize(&size, file) && size == 4 &&
                    !nn::fs::ReadFile(file, 0, record, sizeof(record));
    nn::fs::CloseFile(file);
    if (!ok || record[0] != 'M' || record[1] != 1 || record[2] > 1 ||
        record[3] != (record[2] ^ 0xffu)) return false;
    enabled = record[2] != 0;
    return true;
}
static bool Write(unsigned id, bool enabled) {
    if (!sd) return false;
    nn::fs::FileHandle file{};
    if (nn::fs::OpenFile(&file, Path(id), nn::fs::OpenMode_Write)) {
        if (nn::fs::CreateFile(Path(id), 4) ||
            nn::fs::OpenFile(&file, Path(id), nn::fs::OpenMode_Write)) return false;
    }
    const unsigned char record[4] = {'M', 1, static_cast<unsigned char>(enabled),
                                    static_cast<unsigned char>(enabled ? 0xfe : 0xff)};
    const auto result = nn::fs::WriteFile(file, 0, record, sizeof(record),
        nn::fs::WriteOption::CreateOption(nn::fs::WriteOptionFlag_Flush));
    nn::fs::CloseFile(file);
    bool verify = false;
    return !result && Read(id, verify) && verify == enabled;
}
static void Tick(int slot, bool allowed, int firstPort, int secondPort) {
    if (!installed || slot < 0 || slot >= 2) return;
    if (!loaded) {
        // Only the game thread mounts and accesses files, after stage init.
        if (!sd) sd = !nn::fs::MountSdCardForDebug("motion");
        bool values[2] = {ocoop::config::Get().motionAssistP1, ocoop::config::Get().motionAssistP2};
        for (unsigned i = 0; i < 2; ++i) Read(i, values[i]);
        Guard guard;
        if (!guard.acquired) return;
        for (unsigned i = 0; i < 2; ++i) lanes[i].state.enabled = values[i];
        loaded = true;
        Logging.Log("[OCoop] Motion Assist P1=%d P2=%d persistence=%d", values[0], values[1], sd);
    }
    bool dirty = false, enabled = false, poll = false;
    {
        Guard guard;
        if (!guard.acquired) return;
        auto& lane = lanes[slot];
        if ((!lane.gateSeen || lane.lastAllowed != allowed) && lane.gateReports < 12) {
            ++lane.gateReports;
            lane.gateSeen = true;
            lane.lastAllowed = allowed;
            Logging.Log("[OCoop] Motion Assist gate P%d gamePorts=%d/%d sdkId=%d allowed=%d scene=%d",
                        slot+1, firstPort, secondPort, slot, int(allowed),
                        int(sceneReady.load(std::memory_order_acquire)));
        }
        if (!allowed) {
            lane.state.Suspend();
            lane.lastPlay = 0;
        } else {
            lane.lastPlay = Now();
            // Fallback: some game input wrappers bypass the hooked native
            // FullKey getter. Poll its original read-only API when no fresh
            // native pad callback was observed. Never feed filtered input
            // back into the edge detector.
            poll = Allowed(lane, lane.lastPlay) &&
                Fresh(lane.lastPlay, lane.lastSensor, 250) &&
                !Fresh(lane.lastPlay, lane.lastNativePad, 70);
        }
        dirty = lane.dirty;
        enabled = lane.state.enabled;
        lane.dirty = false;
    }
    if (poll) {
        Pad raw{};
        const std::uint32_t id = unsigned(slot);
        if (PadStates::Orig(&raw, 1, id) == 1)
            Process(&raw, 1, id, false);
    }
    if (dirty) {
        const bool saved = Write(unsigned(slot), enabled);
        Logging.Log("[OCoop] P%d Motion Assist %s (%s)", slot + 1,
                    enabled ? "ON" : "OFF", saved ? "saved" : "session only");
    }
}
} // namespace motionassist
