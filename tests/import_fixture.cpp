#include <windows.h>

extern "C" __declspec(dllimport) DWORD WINAPI XInputGetState(DWORD, void*);
extern "C" __declspec(dllexport) DWORD WINAPI Probe() {
    return XInputGetState(0, nullptr);
}
