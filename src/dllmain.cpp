#include "proxy.h"

#include <intrin.h>
#include <atomic>

Config g_cfg;

static HMODULE       g_real = nullptr;
static std::atomic<bool> g_connected[4]  = {};

typedef DWORD (WINAPI* PFN_GetState)(DWORD, void*);
typedef DWORD (WINAPI* PFN_SetState)(DWORD, XINPUT_VIBRATION_*);
typedef DWORD (WINAPI* PFN_GetCaps)(DWORD, DWORD, void*);
typedef void  (WINAPI* PFN_Enable)(BOOL);
typedef DWORD (WINAPI* PFN_GetDSound)(DWORD, GUID*, GUID*);
typedef DWORD (WINAPI* PFN_GetBattery)(DWORD, BYTE, void*);
typedef DWORD (WINAPI* PFN_GetKeystroke)(DWORD, DWORD, void*);
typedef DWORD (WINAPI* PFN_GetStateEx)(DWORD, void*);
typedef DWORD (WINAPI* PFN_WaitGuide)(DWORD, DWORD, void*);
typedef DWORD (WINAPI* PFN_CancelGuide)(DWORD);
typedef DWORD (WINAPI* PFN_PowerOff)(DWORD);

static PFN_GetState     r_GetState;
static PFN_SetState     r_SetState;
static PFN_GetCaps      r_GetCaps;
static PFN_Enable       r_Enable;
static PFN_GetDSound    r_GetDSound;
static PFN_GetBattery   r_GetBattery;
static PFN_GetKeystroke r_GetKeystroke;
static PFN_GetStateEx   r_GetStateEx;
static PFN_WaitGuide    r_WaitGuide;
static PFN_CancelGuide  r_CancelGuide;
static PFN_PowerOff     r_PowerOff;

static void LoadReal() {
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    wcscat_s(sys, L"\\xinput1_3.dll");
    g_real = LoadLibraryW(sys);
    if (!g_real) return;

    r_GetState     = (PFN_GetState)    GetProcAddress(g_real, "XInputGetState");
    r_SetState     = (PFN_SetState)    GetProcAddress(g_real, "XInputSetState");
    r_GetCaps      = (PFN_GetCaps)     GetProcAddress(g_real, "XInputGetCapabilities");
    r_Enable       = (PFN_Enable)      GetProcAddress(g_real, "XInputEnable");
    r_GetDSound    = (PFN_GetDSound)   GetProcAddress(g_real, "XInputGetDSoundAudioDeviceGuids");
    r_GetBattery   = (PFN_GetBattery)  GetProcAddress(g_real, "XInputGetBatteryInformation");
    r_GetKeystroke = (PFN_GetKeystroke)GetProcAddress(g_real, "XInputGetKeystroke");
    r_GetStateEx   = (PFN_GetStateEx)  GetProcAddress(g_real, MAKEINTRESOURCEA(100));
    r_WaitGuide    = (PFN_WaitGuide)   GetProcAddress(g_real, MAKEINTRESOURCEA(101));
    r_CancelGuide  = (PFN_CancelGuide) GetProcAddress(g_real, MAKEINTRESOURCEA(102));
    r_PowerOff     = (PFN_PowerOff)    GetProcAddress(g_real, MAKEINTRESOURCEA(103));
}

static const uint8_t kWrapperSig[] = {
    0x48, 0x83, 0xEC, 0x28,
    0x41, 0x0F, 0xB7, 0x00,
    0x48, 0x8D, 0x54, 0x24, 0x40,
    0x66, 0x89, 0x44, 0x24, 0x40,
    0x41, 0x0F, 0xB7, 0x40, 0x02,
    0x66, 0x89, 0x44, 0x24, 0x42,
    0xE8,
};
static const size_t kWrapperLen = 33;

static bool SafeRead(const void* src, void* dst, size_t n) {
    __try {
        memcpy(dst, src, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

enum class CallerKind { Unknown, NativeWrapper, Foreign };
static std::atomic<int> g_callerKind{ (int)CallerKind::Unknown };
static std::atomic<long> g_validated{ 0 };
static std::atomic<long> g_rejected{ 0 };
static std::atomic<long> g_sigMiss{ 0 };

static std::atomic<uint32_t> g_peakLo{ 0 }, g_peakHi{ 0 };
static std::atomic<uint32_t> g_peakLT{ 0 }, g_peakRT{ 0 };

static std::atomic<uint32_t> g_recLo{ 0 }, g_recHi{ 0 }, g_recLT{ 0 }, g_recRT{ 0 };

static void NotePeaks(const NativeHaptics& h) {
    auto bump = [](std::atomic<uint32_t>& slot, uint32_t v) {
        uint32_t cur = slot.load(std::memory_order_relaxed);
        while (v > cur && !slot.compare_exchange_weak(cur, v, std::memory_order_relaxed)) {}
    };
    bump(g_peakLo, h.lowFreq);
    bump(g_peakHi, h.highFreq);
    bump(g_peakLT, (uint32_t)(h.leftTrigger  * 1000.0f));
    bump(g_peakRT, (uint32_t)(h.rightTrigger * 1000.0f));
    bump(g_recLo, h.lowFreq);
    bump(g_recHi, h.highFreq);
    bump(g_recLT, (uint32_t)(h.leftTrigger  * 1000.0f));
    bump(g_recRT, (uint32_t)(h.rightTrigger * 1000.0f));
}

static bool CallerIsNativeWrapper(const void* retAddr) {
    if (!retAddr) return false;
    const uint8_t* start = (const uint8_t*)retAddr - kWrapperLen;
    uint8_t buf[sizeof(kWrapperSig)];
    if (!SafeRead(start, buf, sizeof(buf))) return false;
    return memcmp(buf, kWrapperSig, sizeof(kWrapperSig)) == 0;
}

extern "C" {

static std::atomic<long> g_nGetState{ 0 }, g_nSetState{ 0 }, g_nGetCaps{ 0 },
                         g_nGetStateEx{ 0 }, g_nGetBattery{ 0 }, g_nEnable{ 0 };
static std::atomic<long> g_connectedMask{ 0 };

static std::atomic<long> g_viaDirect{ 0 };

static DWORD Impl_GetState(DWORD idx, void* state) {
    g_nGetState.fetch_add(1, std::memory_order_relaxed);
    DWORD rc = r_GetState ? r_GetState(idx, state) : ERROR_DEVICE_NOT_CONNECTED;
    if (idx < 4) {
        bool on = (rc == ERROR_SUCCESS);
        g_connected[idx].store(on, std::memory_order_relaxed);
        if (on) g_connectedMask.fetch_or(1 << idx, std::memory_order_relaxed);
    }
    return rc;
}

DWORD WINAPI XInputGetState(DWORD idx, void* state) {
    return Impl_GetState(idx, state);
}
DWORD WINAPI Direct_XInputGetState(DWORD idx, void* state) {
    g_viaDirect.fetch_add(1, std::memory_order_relaxed);
    return Impl_GetState(idx, state);
}

static DWORD Impl_SetState(DWORD idx, XINPUT_VIBRATION_* vib, void* r8, const void* ret) {
    g_nSetState.fetch_add(1, std::memory_order_relaxed);

    if (g_cfg.enabled && vib) {
        if (!CallerIsNativeWrapper(ret)) {
            g_sigMiss.fetch_add(1, std::memory_order_relaxed);
        } else {
            NativeHaptics h{};
            bool read = SafeRead(r8, &h, sizeof(h));
            bool motorsAgree = read && h.lowFreq == vib->wLeftMotorSpeed &&
                                       h.highFreq == vib->wRightMotorSpeed;
            bool sane = motorsAgree &&
                        h.leftTrigger  >= 0.0f && h.leftTrigger  <= 1.0f &&
                        h.rightTrigger >= 0.0f && h.rightTrigger <= 1.0f;

            if (sane) {
                g_callerKind.exchange((int)CallerKind::NativeWrapper);
                g_validated.fetch_add(1, std::memory_order_relaxed);
                NotePeaks(h);

                if (g_cfg.swapTriggers) {
                    float t = h.leftTrigger; h.leftTrigger = h.rightTrigger; h.rightTrigger = t;
                }
                HapticsSubmit((int)idx, h);

                if (g_cfg.suppressXInput && HapticsHealthy()) {
                    return (idx < 4 && !g_connected[idx].load(std::memory_order_relaxed))
                               ? ERROR_DEVICE_NOT_CONNECTED : ERROR_SUCCESS;
                }
            } else {
                g_rejected.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }

    return r_SetState ? r_SetState(idx, vib) : ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI XInputSetState(DWORD idx, XINPUT_VIBRATION_* vib, void* r8) {
    return Impl_SetState(idx, vib, r8, _ReturnAddress());
}
DWORD WINAPI Direct_XInputSetState(DWORD idx, XINPUT_VIBRATION_* vib, void* r8) {
    g_viaDirect.fetch_add(1, std::memory_order_relaxed);
    return Impl_SetState(idx, vib, r8, _ReturnAddress());
}

static DWORD Impl_GetCaps(DWORD idx, DWORD flags, void* caps) {
    g_nGetCaps.fetch_add(1, std::memory_order_relaxed);
    return r_GetCaps ? r_GetCaps(idx, flags, caps) : ERROR_DEVICE_NOT_CONNECTED;
}
DWORD WINAPI XInputGetCapabilities(DWORD idx, DWORD flags, void* caps) {
    return Impl_GetCaps(idx, flags, caps);
}
DWORD WINAPI Direct_XInputGetCapabilities(DWORD idx, DWORD flags, void* caps) {
    g_viaDirect.fetch_add(1, std::memory_order_relaxed);
    return Impl_GetCaps(idx, flags, caps);
}
void WINAPI XInputEnable(BOOL enable) {
    g_nEnable.fetch_add(1, std::memory_order_relaxed);
    if (r_Enable) r_Enable(enable);
}
DWORD WINAPI XInputGetDSoundAudioDeviceGuids(DWORD idx, GUID* r, GUID* c) {
    return r_GetDSound ? r_GetDSound(idx, r, c) : ERROR_DEVICE_NOT_CONNECTED;
}
DWORD WINAPI XInputGetBatteryInformation(DWORD idx, BYTE type, void* info) {
    return r_GetBattery ? r_GetBattery(idx, type, info) : ERROR_DEVICE_NOT_CONNECTED;
}
DWORD WINAPI XInputGetKeystroke(DWORD idx, DWORD res, void* ks) {
    return r_GetKeystroke ? r_GetKeystroke(idx, res, ks) : ERROR_DEVICE_NOT_CONNECTED;
}
DWORD WINAPI XInputGetStateEx(DWORD idx, void* state) {
    g_nGetStateEx.fetch_add(1, std::memory_order_relaxed);
    return r_GetStateEx ? r_GetStateEx(idx, state) : ERROR_DEVICE_NOT_CONNECTED;
}
DWORD WINAPI XInputWaitForGuideButton(DWORD idx, DWORD flags, void* p) {
    return r_WaitGuide ? r_WaitGuide(idx, flags, p) : ERROR_DEVICE_NOT_CONNECTED;
}
DWORD WINAPI XInputCancelGuideButtonWait(DWORD idx) {
    return r_CancelGuide ? r_CancelGuide(idx) : ERROR_DEVICE_NOT_CONNECTED;
}
DWORD WINAPI XInputPowerOffController(DWORD idx) {
    return r_PowerOff ? r_PowerOff(idx) : ERROR_DEVICE_NOT_CONNECTED;
}

} // extern "C"

static DWORD WINAPI InitThread(LPVOID) {
    if (g_cfg.enabled) {
        HapticsStart();
        // Loading as xinput1_3.dll already redirects the game's imports through
        // this proxy. Rewriting the main executable's IAT can trip FH4's
        // runtime integrity checks during PR-stunt state transitions.
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hMod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hMod);
        LoadReal();
        HANDLE thread = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    } else if (reason == DLL_PROCESS_DETACH) {
        HapticsStop();
    }
    return TRUE;
}
