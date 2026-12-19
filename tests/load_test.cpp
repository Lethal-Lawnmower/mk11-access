// SPDX-License-Identifier: GPL-3.0-only
// Loads the stand-in dinput8.dll as a game would. Run with MKA_SILENT=1.
#include <windows.h>
#include <unknwn.h>
#include <cstdio>
int wmain() {
    const HMODULE module = LoadLibraryW(L".\\dinput8.dll");
    if (!module) { std::printf("FAIL load %lu\n", GetLastError()); return 1; }
    using Create = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, void**, IUnknown*);
    auto create = (Create)(void*)GetProcAddress(module, "DirectInput8Create");
    static const GUID IID_DI8W = {0xBF798031, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};
    void* object = nullptr;
    const HRESULT hr = create ? create(GetModuleHandleW(nullptr), 0x0800, IID_DI8W, &object, nullptr) : E_FAIL;
    std::printf("%s DirectInput8Create hr=0x%08lx\n", SUCCEEDED(hr) && object ? "ok  " : "FAIL", hr);
    Sleep(4000);
    return SUCCEEDED(hr) ? 0 : 1;
}
