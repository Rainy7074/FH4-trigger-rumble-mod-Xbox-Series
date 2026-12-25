#include "../src/proxy.h"
#include <cstdio>
#include <cstring>

extern "C" {
__declspec(dllimport) DWORD WINAPI XInputGetState(DWORD, void*);
__declspec(dllimport) DWORD WINAPI XInputSetState(DWORD, XINPUT_VIBRATION_*);
__declspec(dllimport) DWORD WINAPI XInputGetCapabilities(DWORD, DWORD, void*);
__declspec(dllimport) BOOL WINAPI TestPrepare();
__declspec(dllimport) int WINAPI TestRedirect(BOOL);
__declspec(dllimport) long WINAPI TestDirectCalls();
__declspec(dllimport) int WINAPI TestSubmitted();
__declspec(dllimport) BOOL WINAPI TestInstallForeignHook();
}

#define CHECK(condition) do { if (!(condition)) { \
    printf("FAIL line %d: %s\n", __LINE__, #condition); return 1; \
} } while (0)

int main() {
    CHECK(TestPrepare());
    HMODULE proxy = GetModuleHandleW(L"fh4_test_proxy.dll");
    CHECK(proxy);
    void* entry = (void*)GetProcAddress(proxy, "XInputGetState");
    BYTE originalEntry[16];
    memcpy(originalEntry, entry, sizeof(originalEntry));

    HMODULE fixture = LoadLibraryW(L"import_fixture.dll");
    CHECK(fixture);
    auto probe = (DWORD(WINAPI*)())GetProcAddress(fixture, "Probe");
    CHECK(probe && probe() == ERROR_SUCCESS);

    CHECK(TestRedirect(FALSE) == 0);
    CHECK(XInputGetState(0, nullptr) == ERROR_SUCCESS);
    CHECK(TestDirectCalls() == 0);
    CHECK(TestRedirect(TRUE) == 3);
    CHECK(XInputGetState(0, nullptr) == ERROR_SUCCESS);
    XINPUT_VIBRATION_ vibration{ 100, 200 };
    CHECK(XInputSetState(0, &vibration) == 77);
    CHECK(XInputGetCapabilities(0, 0, nullptr) == ERROR_SUCCESS);
    CHECK(TestDirectCalls() == 3);
    CHECK(TestSubmitted() == 0); // A normal two-argument XInput call has no native R8 block.
    CHECK(probe() == ERROR_SUCCESS && TestDirectCalls() == 3);
    CHECK(FreeLibrary(fixture));
    CHECK(TestRedirect(TRUE) == 0);

    for (int i = 0; i < 20; ++i) {
        fixture = LoadLibraryW(L"import_fixture.dll");
        CHECK(fixture);
        probe = (DWORD(WINAPI*)())GetProcAddress(fixture, "Probe");
        CHECK(probe && probe() == ERROR_SUCCESS && TestDirectCalls() == 3);
        CHECK(FreeLibrary(fixture));
        CHECK(TestRedirect(TRUE) == 0);
    }
    puts("PASS: only main executable imports redirected; DLL load/unload leaves no cached slots");

    CHECK(TestInstallForeignHook());
    CHECK(XInputGetState(0, nullptr) == 1234);
    CHECK(TestRedirect(TRUE) == 0);
    CHECK(XInputGetState(0, nullptr) == 1234);
    CHECK(memcmp(originalEntry, entry, sizeof(originalEntry)) == 0);
    puts("PASS: disabled initialization, later third-party hooks and function entry bytes preserved");
    puts("All regression tests passed.");
    return 0;
}
