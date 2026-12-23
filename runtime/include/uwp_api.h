#pragma once

// Port UWP: llamadas de Win32 que las cabeceras de UWP ocultan o cambian. Se buscan en tiempo de
// ejecución, como en las pruebas de la Fase 1 en la Xbox Series X. Incluir solo desde un .cpp,
// después de los demás includes.
#if defined(OTHERM_UWP)

#include <windows.h>

namespace OthermUwp {

template <typename F>
F Api(const char* name) {
    static const wchar_t* const kModules[] = {L"kernelbase.dll", L"kernel32.dll",
                                              L"api-ms-win-core-memory-l1-1-6.dll"};
    for (const wchar_t* module : kModules) {
        if (HMODULE handle = GetModuleHandleW(module)) {
            if (FARPROC proc = GetProcAddress(handle, name)) return reinterpret_cast<F>(proc);
        }
    }
    return nullptr;
}

inline PVOID AddVectoredHandler(ULONG first, LONG(NTAPI* handler)(EXCEPTION_POINTERS*)) {
    static const auto fn = Api<PVOID(WINAPI*)(ULONG, LONG(NTAPI*)(EXCEPTION_POINTERS*))>("AddVectoredExceptionHandler");
    return fn ? fn(first, handler) : nullptr;
}

inline HANDLE CreateMapping(HANDLE file, void* security, DWORD protect, DWORD sizeHigh, DWORD sizeLow, PCWSTR name) {
    static const auto fn = Api<HANDLE(WINAPI*)(HANDLE, void*, ULONG, ULONG64, PCWSTR)>("CreateFileMappingFromApp");
    return fn ? fn(file, security, protect, (static_cast<ULONG64>(sizeHigh) << 32) | sizeLow, name) : nullptr;
}

inline PVOID MapView(HANDLE section, DWORD access, DWORD offsetHigh, DWORD offsetLow, SIZE_T size) {
    static const auto fn = Api<PVOID(WINAPI*)(HANDLE, ULONG, ULONG64, SIZE_T)>("MapViewOfFileFromApp");
    if (access == FILE_MAP_ALL_ACCESS) access = FILE_MAP_READ | FILE_MAP_WRITE;  // lo probado en la Fase 1
    return fn ? fn(section, access, (static_cast<ULONG64>(offsetHigh) << 32) | offsetLow, size) : nullptr;
}

inline BOOL Protect(void* address, SIZE_T size, DWORD protection, DWORD* previous) {
    static const auto fn = Api<BOOL(WINAPI*)(PVOID, SIZE_T, ULONG, PULONG)>("VirtualProtectFromApp");
    return fn ? fn(address, size, protection, previous) : FALSE;
}

inline void* ThreadToFiber(void* parameter) {
    static const auto fn = Api<void*(WINAPI*)(void*)>("ConvertThreadToFiber");
    return fn ? fn(parameter) : nullptr;
}

inline BOOL FiberToThread() {
    static const auto fn = Api<BOOL(WINAPI*)()>("ConvertFiberToThread");
    return fn ? fn() : FALSE;
}

inline void* NewFiber(SIZE_T stackSize, void (*entry)(void*), void* argument) {
    static const auto fn = Api<void*(WINAPI*)(SIZE_T, void (*)(void*), void*)>("CreateFiber");
    return fn ? fn(stackSize, entry, argument) : nullptr;
}

inline void RemoveFiber(void* fiber) {
    static const auto fn = Api<void(WINAPI*)(void*)>("DeleteFiber");
    if (fn) fn(fiber);
}

inline void SwitchFiber(void* fiber) {
    static const auto fn = Api<void(WINAPI*)(void*)>("SwitchToFiber");
    if (fn) fn(fiber);
}

}  // namespace OthermUwp

#endif  // OTHERM_UWP
