#include "proxy.h"

#include <psapi.h>
#include <atomic>

namespace {

struct Redirect {
    void* from;
    void* to;
};

// No slot addresses survive initialization. In particular, imports belonging
// to unloadable DLLs must never be patched or retained here.
std::atomic<bool> g_scanned{ false };

bool InImage(size_t imageSize, size_t offset, size_t bytes) {
    return offset <= imageSize && bytes <= imageSize - offset;
}

bool ReadImage(const BYTE* base, size_t imageSize, size_t offset, void* out, size_t bytes) {
    if (!InImage(imageSize, offset, bytes)) return false;
    SIZE_T read = 0;
    return ReadProcessMemory(GetCurrentProcess(), base + offset, out, bytes, &read) &&
           read == bytes;
}

bool WriteSlot(void** slot, void* expected, void* replacement) {
    if ((uintptr_t)slot % alignof(void*) != 0) return false;

    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(slot, &info, sizeof(info)) || info.State != MEM_COMMIT ||
        (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;

    // VirtualProtect affects a whole page. Preserve execute permission in case
    // an image puts its IAT and instructions on the same page.
    const bool executable = (info.Protect &
        (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(void*),
                        executable ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE, &old)) return false;

    bool changed = false;
    __try {
        // An overlay may have changed this slot since it was read. Never
        // overwrite a different owner's hook, and never publish a torn pointer.
        changed = InterlockedCompareExchangePointer(slot, replacement, expected) == expected;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}

    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), old, &ignored);
    return changed;
}

int ScanImage(BYTE* base, size_t mappedSize, const Redirect* redirects, size_t count) {
    static_assert(sizeof(void*) == 8, "FH4 requires an x64 build");

    IMAGE_DOS_HEADER dos{};
    if (!ReadImage(base, mappedSize, 0, &dos, sizeof(dos)) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0) return 0;

    IMAGE_NT_HEADERS64 nt{};
    if (!ReadImage(base, mappedSize, (size_t)dos.e_lfanew, &nt, sizeof(nt)) ||
        nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt.FileHeader.SizeOfOptionalHeader < sizeof(IMAGE_OPTIONAL_HEADER64) ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt.OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_IMPORT) return 0;

    const size_t imageSize = nt.OptionalHeader.SizeOfImage;
    if (imageSize > mappedSize ||
        !InImage(imageSize, (size_t)dos.e_lfanew, sizeof(nt))) return 0;

    const auto& dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress || dir.Size < sizeof(IMAGE_IMPORT_DESCRIPTOR) ||
        !InImage(imageSize, dir.VirtualAddress, dir.Size)) return 0;

    int changed = 0;
    const size_t descriptors = dir.Size / sizeof(IMAGE_IMPORT_DESCRIPTOR);
    for (size_t i = 0; i < descriptors; ++i) {
        IMAGE_IMPORT_DESCRIPTOR imp{};
        const size_t offset = (size_t)dir.VirtualAddress + i * sizeof(imp);
        if (!ReadImage(base, imageSize, offset, &imp, sizeof(imp)) || !imp.Name) break;
        if (!imp.FirstThunk || imp.FirstThunk % alignof(void*) != 0 ||
            !InImage(imageSize, imp.FirstThunk, sizeof(IMAGE_THUNK_DATA64))) continue;

        // Even a missing terminator cannot make this walk escape the image.
        const size_t thunks = (imageSize - imp.FirstThunk) / sizeof(IMAGE_THUNK_DATA64);
        for (size_t j = 0; j < thunks; ++j) {
            IMAGE_THUNK_DATA64 thunk{};
            const size_t thunkOffset = (size_t)imp.FirstThunk + j * sizeof(thunk);
            if (!ReadImage(base, imageSize, thunkOffset, &thunk, sizeof(thunk)) ||
                !thunk.u1.Function) break;

            for (size_t k = 0; k < count; ++k) {
                const auto& r = redirects[k];
                if (!r.from || r.from == r.to || (void*)thunk.u1.Function != r.from) continue;
                if (WriteSlot((void**)(base + thunkOffset), r.from, r.to)) ++changed;
                break;
            }
        }
    }
    return changed;
}

} // namespace

int RedirectIatScan() {
    if (!g_cfg.enabled || g_scanned.exchange(true)) return 0;

    // The main executable stays mapped for the process lifetime. Do not
    // enumerate other modules, and do not reassert slots modified later.
    HMODULE game = GetModuleHandleW(nullptr);
    MODULEINFO info{};
    if (!game || !GetModuleInformation(GetCurrentProcess(), game, &info, sizeof(info))) return 0;

    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR)&RedirectIatScan, &self)) return 0;

    const Redirect redirects[] = {
        { (void*)GetProcAddress(self, MAKEINTRESOURCEA(2)), (void*)&Direct_XInputGetState },
        { (void*)GetProcAddress(self, MAKEINTRESOURCEA(3)), (void*)&Direct_XInputSetState },
        { (void*)GetProcAddress(self, MAKEINTRESOURCEA(4)), (void*)&Direct_XInputGetCapabilities },
    };
    return ScanImage((BYTE*)game, info.SizeOfImage, redirects, _countof(redirects));
}
