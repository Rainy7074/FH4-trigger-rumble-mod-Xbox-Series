#pragma once

#include <windows.h>
#include <cstdint>

// ---------------------------------------------------------------------------
// The native haptic state block that ForzaHorizon4.exe builds every frame.
//
// Found by disassembling the decrypted image (the on-disk .text is encrypted,
// so the process had to be dumped live). The engine fills an array of these -
// one per controller slot - and then feeds only the first two fields to
// XInputSetState, because XINPUT_VIBRATION has nowhere to put the other two.
//
//   loop at rva 0x032e7246:
//       movzx eax, word ptr [rcx+0x6c]   ; -> lowFreq
//       movzx eax, word ptr [rcx+0x70]   ; -> highFreq
//       call  qword ptr [rax+0x50]       ; virtual, writes &entry.leftTrigger
//                                        ;                and &entry.rightTrigger
//
//   wrapper at rva 0x032fd4d0:
//       movzx eax, word ptr [r8]         ; only +0 and +2 survive
//       movzx eax, word ptr [r8+2]
//       call  XInputSetState             ; r8 still points at the full block
// ---------------------------------------------------------------------------
#pragma pack(push, 1)
struct NativeHaptics {
    uint16_t lowFreq;      // +0  big motor,   0..65535  (XInput wLeftMotorSpeed)
    uint16_t highFreq;     // +2  small motor, 0..65535  (XInput wRightMotorSpeed)
    float    leftTrigger;  // +4  LT impulse motor, 0..1  <- discarded by XInput
    float    rightTrigger; // +8  RT impulse motor, 0..1  <- discarded by XInput
};
#pragma pack(pop)
static_assert(sizeof(NativeHaptics) == 12, "native block is 12 bytes");

struct XINPUT_VIBRATION_ {
    WORD wLeftMotorSpeed;
    WORD wRightMotorSpeed;
};

struct Config {
    bool  enabled          = true;
    bool  swapTriggers     = false;
    float triggerScale     = 1.0f;
    float triggerGamma     = 1.0f;
    float triggerFloor     = 0.0f;
    float motorScale       = 1.0f;
    float motorCeiling     = 1.0f;
    float motorSlewPerSec  = 0.0f;
    int   outputHz         = 120;
    int   forcePadIndex    = -1;
    bool  suppressXInput   = true;
    int   idleTimeoutMs    = 1500;
    // Full-detail release configuration (matches the published DLL):
    // WGI only (2); suppressXInput is enabled above.
    int   backend          = 2;
};

extern Config g_cfg;

bool  HapticsStart();
void  HapticsStop();
void  HapticsSubmit(int padIndex, const NativeHaptics& h);
bool  HapticsHealthy();
int   HapticsPadCount();
const char* HapticsBackendName();

struct IRumbleOut {
    virtual ~IRumbleOut() = default;
    virtual const char* Name() const = 0;
    virtual bool Init() = 0;
    virtual void Shutdown() = 0;
    virtual void Poll() = 0;
    virtual int  DeviceCount() const = 0;
    virtual bool Send(int padIndex, float lo, float hi, float lt, float rt) = 0;
};

IRumbleOut* CreateGameInputOut();
IRumbleOut* CreateWgiOut();

// One initialization pass over the main executable's IAT only.
int  RedirectIatScan();

extern "C" {
DWORD WINAPI Direct_XInputGetState(DWORD idx, void* state);
DWORD WINAPI Direct_XInputSetState(DWORD idx, struct XINPUT_VIBRATION_* vib, void* r8);
DWORD WINAPI Direct_XInputGetCapabilities(DWORD idx, DWORD flags, void* caps);
}
