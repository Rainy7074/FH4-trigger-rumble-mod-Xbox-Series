#include "proxy.h"

#include <winrt/Windows.Foundation.h>

#include <atomic>
#include <thread>
#include <cmath>

using namespace winrt;

namespace {

struct Slot {
    std::atomic<uint64_t> packed{ 0 };
    std::atomic<uint32_t> tick{ 0 };
    std::atomic<bool>     active{ false };
};

Slot                     g_slot[4];
std::atomic<bool>        g_running{ false };
std::atomic<bool>        g_healthy{ false };
std::atomic<int>         g_padCount{ 0 };
std::atomic<const char*> g_backendName{ "(none)" };
std::thread              g_worker;

inline uint64_t pack(uint16_t lo, uint16_t hi, float lt, float rt) {
    auto q = [](float v) -> uint64_t {
        if (!(v > 0.0f)) return 0;
        if (v > 1.0f) v = 1.0f;
        return (uint64_t)lrintf(v * 65535.0f);
    };
    return (uint64_t)lo | ((uint64_t)hi << 16) | (q(lt) << 32) | (q(rt) << 48);
}

inline float shape(float v, float scale, float gamma, float floorLvl) {
    if (!(v > 0.0f)) return 0.0f;
    if (gamma != 1.0f) v = powf(v, gamma);
    v *= scale;
    if (floorLvl > 0.0f && v > 0.0f) v = floorLvl + (1.0f - floorLvl) * v;
    if (v > 1.0f) v = 1.0f;
    return v;
}

IRumbleOut* PickBackend(IRumbleOut*& gi, IRumbleOut*& wgi) {
    if (gi && gi->DeviceCount() > 0) return gi;
    if (wgi && wgi->DeviceCount() > 0) return wgi;
    return nullptr;
}

void Worker() {
    try {
        init_apartment(apartment_type::multi_threaded);
    } catch (...) {}

    IRumbleOut* gi = nullptr;
    IRumbleOut* wgi = nullptr;

    if (g_cfg.backend == 0 || g_cfg.backend == 1) {
        gi = CreateGameInputOut();
        if (!gi->Init()) { gi->Shutdown(); delete gi; gi = nullptr; }
    }
    if (g_cfg.backend == 0 || g_cfg.backend == 2) {
        wgi = CreateWgiOut();
        if (!wgi->Init()) { wgi->Shutdown(); delete wgi; wgi = nullptr; }
    }
    if (!gi && !wgi) {
        return;
    }

    uint64_t lastSent[4] = { ~0ull, ~0ull, ~0ull, ~0ull };
    uint32_t lastSendTick[4] = {};
    float    slewLo[4] = {}, slewHi[4] = {};
    uint32_t lastPoll = 0;
    IRumbleOut* activePrev = nullptr;

    const int hz = (g_cfg.outputHz < 30) ? 30 : (g_cfg.outputHz > 500 ? 500 : g_cfg.outputHz);
    const DWORD period = (DWORD)(1000 / hz);

    while (g_running.load(std::memory_order_relaxed)) {
        uint32_t now = GetTickCount();

        if (now - lastPoll > 1000) {
            lastPoll = now;
            if (gi)  gi->Poll();
            if (wgi) wgi->Poll();
        }

        IRumbleOut* out = PickBackend(gi, wgi);
        if (out != activePrev) {
            activePrev = out;
            if (out) {
                g_backendName.store(out->Name());
            } else {
                g_backendName.store("(none)");
            }
        }
        if (!out) {
            g_healthy.store(false, std::memory_order_relaxed);
            g_padCount.store(0, std::memory_order_relaxed);
            Sleep(200);
            continue;
        }
        g_healthy.store(true, std::memory_order_relaxed);
        g_padCount.store(out->DeviceCount(), std::memory_order_relaxed);

        for (int i = 0; i < 4; ++i) {
            if (!g_slot[i].active.load(std::memory_order_relaxed)) continue;

            uint64_t p = g_slot[i].packed.load(std::memory_order_relaxed);
            uint32_t t = g_slot[i].tick.load(std::memory_order_relaxed);

            if (g_cfg.idleTimeoutMs > 0 && (int)(now - t) > g_cfg.idleTimeoutMs)
                p = 0;

            bool changed = (p != lastSent[i]);
            bool refresh = (now - lastSendTick[i]) > 250;
            if (!changed && !refresh && g_cfg.motorSlewPerSec <= 0.0f) continue;

            float lo = (float)(uint16_t)( p        & 0xffff) / 65535.0f;
            float hi = (float)(uint16_t)((p >> 16) & 0xffff) / 65535.0f;
            float lt = (float)(uint16_t)((p >> 32) & 0xffff) / 65535.0f;
            float rt = (float)(uint16_t)((p >> 48) & 0xffff) / 65535.0f;

            float loOut = shape(lo, g_cfg.motorScale, 1.0f, 0.0f);
            float hiOut = shape(hi, g_cfg.motorScale, 1.0f, 0.0f);
            if (g_cfg.motorCeiling < 1.0f) {
                if (loOut > g_cfg.motorCeiling) loOut = g_cfg.motorCeiling;
                if (hiOut > g_cfg.motorCeiling) hiOut = g_cfg.motorCeiling;
            }
            if (g_cfg.motorSlewPerSec > 0.0f) {
                float step = g_cfg.motorSlewPerSec * (period ? period / 1000.0f : 0.008f);
                auto slew = [step](float& cur, float target) {
                    float d = target - cur;
                    if (d > step) d = step;
                    else if (d < -step) d = -step;
                    cur += d;
                };
                slew(slewLo[i], loOut);
                slew(slewHi[i], hiOut);
                loOut = slewLo[i];
                hiOut = slewHi[i];
            }

            bool ok = out->Send(i, loOut, hiOut,
                shape(lt, g_cfg.triggerScale, g_cfg.triggerGamma, g_cfg.triggerFloor),
                shape(rt, g_cfg.triggerScale, g_cfg.triggerGamma, g_cfg.triggerFloor));
            if (ok) {
                lastSent[i] = p;
                lastSendTick[i] = now;
            }
        }

        Sleep(period ? period : 1);
    }

    if (gi)  { gi->Send(0, 0, 0, 0, 0);  gi->Shutdown(); }
    if (wgi) { wgi->Send(0, 0, 0, 0, 0); wgi->Shutdown(); }
}

} // namespace

bool HapticsStart() {
    if (g_running.exchange(true)) return true;
    try {
        g_worker = std::thread(Worker);
    } catch (...) {
        g_running = false;
        return false;
    }
    for (int i = 0; i < 60 && !g_healthy.load(); ++i) Sleep(50);
    return true;
}

void HapticsStop() {
    if (!g_running.exchange(false)) return;
    if (g_worker.joinable()) g_worker.detach();
}

void HapticsSubmit(int padIndex, const NativeHaptics& h) {
    if (padIndex < 0 || padIndex > 3) return;
    g_slot[padIndex].packed.store(pack(h.lowFreq, h.highFreq, h.leftTrigger, h.rightTrigger),
                                  std::memory_order_relaxed);
    g_slot[padIndex].tick.store(GetTickCount(), std::memory_order_relaxed);
    g_slot[padIndex].active.store(true, std::memory_order_relaxed);
}

bool HapticsHealthy()  { return g_healthy.load(std::memory_order_relaxed); }
int  HapticsPadCount() { return g_padCount.load(std::memory_order_relaxed); }
const char* HapticsBackendName() { return g_backendName.load(std::memory_order_relaxed); }
