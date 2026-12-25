// Exercise the production implementation with output stubs, so the tests do
// not initialize GameInput/WGI or send vibration to a physical controller.
#define DllMain UnusedDllMain
#include "../src/dllmain.cpp"
#undef DllMain
#include "../src/iatredirect.cpp"

#include <cstdio>
#include <cstring>
#include <limits>

static int submitted = 0;
static NativeHaptics captured{};
static bool healthy = true;
static constexpr DWORD fallbackResult = 77;

bool HapticsStart() { return true; }
void HapticsStop() {}
void HapticsSubmit(int, const NativeHaptics& h) { ++submitted; captured = h; }
bool HapticsHealthy() { return healthy; }

static DWORD WINAPI RealGetState(DWORD, void*) { return ERROR_SUCCESS; }
static DWORD WINAPI RealSetState(DWORD, XINPUT_VIBRATION_*) { return fallbackResult; }
static DWORD WINAPI RealGetCaps(DWORD, DWORD, void*) { return ERROR_SUCCESS; }
static DWORD WINAPI ForeignGetState(DWORD, void*) { return 1234; }

#define CHECK(condition) do { if (!(condition)) { \
    printf("FAIL line %d: %s\n", __LINE__, #condition); return false; \
} } while (0)

struct TestImage {
    BYTE* base;
    size_t size;

    TestImage() {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        size = info.dwPageSize;
        base = (BYTE*)VirtualAlloc(nullptr, size * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (base) {
            DWORD old = 0;
            VirtualProtect(base + size, size, PAGE_NOACCESS, &old);
        }
    }
    ~TestImage() { if (base) VirtualFree(base, 0, MEM_RELEASE); }

    bool Protect(DWORD protection) {
        DWORD old = 0;
        return VirtualProtect(base, size, protection, &old) != FALSE;
    }
    DWORD Protection() const {
        MEMORY_BASIC_INFORMATION info{};
        VirtualQuery(base, &info, sizeof(info));
        return info.Protect;
    }
    IMAGE_NT_HEADERS64* Nt() { return (IMAGE_NT_HEADERS64*)(base + 0x80); }
    IMAGE_IMPORT_DESCRIPTOR* Import() { return (IMAGE_IMPORT_DESCRIPTOR*)(base + 0x200); }
    void** Iat() { return (void**)(base + 0x300); }

    void Reset() {
        Protect(PAGE_READWRITE);
        memset(base, 0, size);
        auto* dos = (IMAGE_DOS_HEADER*)base;
        dos->e_magic = IMAGE_DOS_SIGNATURE;
        dos->e_lfanew = 0x80;
        auto* nt = Nt();
        nt->Signature = IMAGE_NT_SIGNATURE;
        nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
        nt->FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER64);
        nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
        nt->OptionalHeader.SizeOfImage = (DWORD)size;
        nt->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT] =
            { 0x200, 2 * sizeof(IMAGE_IMPORT_DESCRIPTOR) };
        Import()->Name = 0x380;
        Import()->FirstThunk = 0x300;
        Iat()[0] = (void*)&XInputGetState;
        Iat()[1] = (void*)&ForeignGetState;
    }
};

static bool TestImageBoundsAndExchange() {
    TestImage image;
    CHECK(image.base);
    const Redirect redirect{ (void*)&XInputGetState, (void*)&Direct_XInputGetState };
    auto scan = [&] { return ScanImage(image.base, image.size, &redirect, 1); };

    image.Reset();
    CHECK(image.Protect(PAGE_READONLY));
    CHECK(scan() == 1);
    CHECK(image.Iat()[0] == redirect.to);
    CHECK(image.Iat()[1] == (void*)&ForeignGetState);
    CHECK(image.Protection() == PAGE_READONLY);
    CHECK(scan() == 0);

    image.Reset();
    image.Iat()[0] = (void*)&ForeignGetState;
    CHECK(image.Protect(PAGE_EXECUTE_READ));
    CHECK(!WriteSlot(image.Iat(), redirect.from, redirect.to));
    CHECK(image.Iat()[0] == (void*)&ForeignGetState);
    CHECK(image.Protection() == PAGE_EXECUTE_READ);
    CHECK(WriteSlot(image.Iat(), (void*)&ForeignGetState, redirect.to));
    CHECK(image.Protection() == PAGE_EXECUTE_READ);

    image.Reset();
    ((IMAGE_DOS_HEADER*)image.base)->e_lfanew = -1;
    CHECK(scan() == 0);
    ((IMAGE_DOS_HEADER*)image.base)->e_lfanew = 0x7fffffff;
    CHECK(scan() == 0);

    image.Reset();
    image.Nt()->OptionalHeader.SizeOfImage = (DWORD)(image.size * 2);
    CHECK(scan() == 0);
    image.Reset();
    image.Nt()->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR32_MAGIC;
    CHECK(scan() == 0);
    image.Reset();
    image.Nt()->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size = 0xffffffff;
    CHECK(scan() == 0);
    image.Reset();
    image.Import()->FirstThunk = (DWORD)image.size;
    CHECK(scan() == 0);
    image.Reset();
    image.Import()->FirstThunk = 0x301;
    CHECK(scan() == 0);

    // Both tables lack terminators. The next page is inaccessible.
    image.Reset();
    image.Nt()->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size =
        sizeof(IMAGE_IMPORT_DESCRIPTOR);
    image.Import()->FirstThunk = (DWORD)(image.size - sizeof(void*));
    *(void**)(image.base + image.size - sizeof(void*)) = redirect.from;
    CHECK(scan() == 1);

    image.Reset();
    CHECK(image.Protect(PAGE_NOACCESS));
    CHECK(scan() == 0);
    CHECK(!WriteSlot(image.Iat(), redirect.from, redirect.to));
    CHECK(image.Protect(PAGE_READWRITE | PAGE_GUARD));
    CHECK(!WriteSlot(image.Iat(), redirect.from, redirect.to));
    CHECK(image.Protection() == (PAGE_READWRITE | PAGE_GUARD));
    puts("PASS: bounded PE reads, conditional IAT writes, page protections");
    return true;
}

static bool TestNativeVibrationCalls() {
    TestImage code;
    TestImage data;
    CHECK(code.base && data.base);
    const void* targets[] = { (void*)&XInputSetState, (void*)&Direct_XInputSetState };
    for (size_t i = 0; i < _countof(targets); ++i) {
        BYTE* wrapper = code.base + i * 128;
        memcpy(wrapper, kWrapperSig, sizeof(kWrapperSig));
        const int32_t displacement = 64 - (int32_t)kWrapperLen;
        memcpy(wrapper + sizeof(kWrapperSig), &displacement, sizeof(displacement));
        const BYTE epilogue[] = { 0x48, 0x83, 0xC4, 0x28, 0xC3 };
        memcpy(wrapper + kWrapperLen, epilogue, sizeof(epilogue));
        // An import-style tail jump preserves both R8 and the wrapper's return address.
        const BYTE jump[] = { 0xFF, 0x25, 0, 0, 0, 0 };
        memcpy(wrapper + 64, jump, sizeof(jump));
        memcpy(wrapper + 64 + sizeof(jump), &targets[i], sizeof(void*));
    }
    CHECK(code.Protect(PAGE_EXECUTE_READ));
    FlushInstructionCache(GetCurrentProcess(), code.base, code.size);

    using NativeCall = DWORD (WINAPI*)(DWORD, void*, const NativeHaptics*);
    for (size_t i = 0; i < _countof(targets); ++i) {
        auto call = (NativeCall)(code.base + i * 128);
        NativeHaptics h{ 12345, 6789, 0.25f, 0.75f };
        submitted = 0;
        CHECK(call(0, nullptr, &h) == ERROR_SUCCESS);
        CHECK(submitted == 1 && memcmp(&h, &captured, sizeof(h)) == 0);

        h = { 65535, 65535, 1.0f, 1.0f };
        submitted = 0;
        CHECK(call(0, nullptr, &h) == ERROR_SUCCESS);
        CHECK(submitted == 1 && memcmp(&h, &captured, sizeof(h)) == 0);

        h.leftTrigger = std::numeric_limits<float>::quiet_NaN();
        submitted = 0;
        CHECK(call(0, nullptr, &h) == fallbackResult && submitted == 0);
        h.leftTrigger = 1.1f;
        CHECK(call(0, nullptr, &h) == fallbackResult && submitted == 0);

        // The wrapper can read the two ordinary motors, but trigger data lies
        // on a PAGE_NOACCESS page. The proxy must fall back without crashing.
        auto* partial = (NativeHaptics*)(data.base + data.size - 4);
        memcpy(partial, &h, 4);
        CHECK(call(0, nullptr, partial) == fallbackResult && submitted == 0);

        h.leftTrigger = 0.5f;
        g_cfg.enabled = false;
        CHECK(call(0, nullptr, &h) == fallbackResult && submitted == 0);
        g_cfg.enabled = true;
        healthy = false;
        CHECK(call(0, nullptr, &h) == fallbackResult && submitted == 1);
        healthy = true;
    }
    puts("PASS: native R8 forwarding through both entries; invalid data and unavailable output fall back");
    return true;
}

static bool TestFullDetailDefaults() {
    if (!g_cfg.enabled || g_cfg.backend != 2 || !g_cfg.suppressXInput) {
        puts("FAIL: full-detail config defaults");
        return false;
    }
    puts("PASS: full-detail defaults (enabled, WGI-only backend, suppressXInput)");
    return true;
}

extern "C" __declspec(dllexport) BOOL WINAPI TestPrepare() {
    r_GetState = RealGetState;
    r_SetState = RealSetState;
    r_GetCaps = RealGetCaps;
    g_connected[0] = true;
    if (!TestFullDetailDefaults()) return FALSE;
    if (!TestImageBoundsAndExchange() || !TestNativeVibrationCalls()) return FALSE;
    submitted = 0;
    g_viaDirect = 0;
    return TRUE;
}

extern "C" __declspec(dllexport) int WINAPI TestRedirect(BOOL enabled) {
    g_cfg.enabled = enabled != FALSE;
    return RedirectIatScan();
}

extern "C" __declspec(dllexport) long WINAPI TestDirectCalls() { return g_viaDirect.load(); }
extern "C" __declspec(dllexport) int WINAPI TestSubmitted() { return submitted; }

extern "C" __declspec(dllexport) BOOL WINAPI TestInstallForeignHook() {
    HMODULE main = GetModuleHandleW(nullptr);
    MODULEINFO info{};
    if (!GetModuleInformation(GetCurrentProcess(), main, &info, sizeof(info))) return FALSE;
    const Redirect redirect{ (void*)&Direct_XInputGetState, (void*)&ForeignGetState };
    return ScanImage((BYTE*)main, info.SizeOfImage, &redirect, 1) == 1;
}
