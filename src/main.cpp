// Proxy for Engine.BuildInfo_Win64_retail.dll, which the game loads from its own folder at start.
#include "common.h"
#include <cstdarg>
#include <cstdio>
#include "MinHook.h"
std::wstring g_dir; Config g_cfg;
static HMODULE g_self; static FILE* g_log; static SRWLOCK g_ll = SRWLOCK_INIT;
void logf(const char* f, ...) {
    if (!g_log) return;
    AcquireSRWLockExclusive(&g_ll);
    va_list a; va_start(a, f); vfprintf(g_log, f, a); va_end(a); fputc('\n', g_log); fflush(g_log);
    ReleaseSRWLockExclusive(&g_ll);
}
bool safe_read(uintptr_t a, void* o, size_t n) {
    SIZE_T g; return a > 0xffff && ReadProcessMemory(GetCurrentProcess(), (void*)a, o, n, &g) && g == n;
}
static std::wstring ini() { return g_dir + L"mec_modern.ini"; }
static int gi(const wchar_t* k, int d) { return GetPrivateProfileIntW(L"mec_modern", k, d, ini().c_str()); }
static void pi(const wchar_t* k, int v) { WritePrivateProfileStringW(L"mec_modern", k, std::to_wstring(v).c_str(), ini().c_str()); }
void config_load() {
    auto& c = g_cfg; auto cl = [](int v, int a, int b) { return v < a ? a : v > b ? b : v; };
    c.fovOn = gi(L"fov_override", c.fovOn); c.fov = (float)cl(gi(L"fov_vertical", (int)c.fov), 50, 120);
    c.dofOff = gi(L"disable_depth_of_field", c.dofOff); c.fpsCap = cl(gi(L"fps_cap", c.fpsCap), 0, 1000);
    if (c.fpsCap && c.fpsCap < 30) c.fpsCap = 30;
    c.fullTextures = gi(L"full_texture_memory", c.fullTextures); c.billboardFix = gi(L"billboard_stutter_fix", c.billboardFix);
    c.tripleBuffer = gi(L"triple_buffering", c.tripleBuffer); c.showFps = gi(L"show_fps", c.showFps);
    c.menuKey = cl(gi(L"menu_key", c.menuKey), 1, 254); config_save();
}
void config_save() {
    auto& c = g_cfg; pi(L"fov_override", c.fovOn); pi(L"fov_vertical", (int)c.fov); pi(L"disable_depth_of_field", c.dofOff);
    pi(L"fps_cap", c.fpsCap); pi(L"full_texture_memory", c.fullTextures); pi(L"billboard_stutter_fix", c.billboardFix);
    pi(L"triple_buffering", c.tripleBuffer); pi(L"show_fps", c.showFps); pi(L"menu_key", c.menuKey);
}
extern "C" __declspec(dllexport) void* getBuildInfo() {
    static void* (*real)() = [] {
        HMODULE m = LoadLibraryW((g_dir + L"Engine.BuildInfo_Win64_retail_original.dll").c_str());
        return m ? (void* (*)())(void*)GetProcAddress(m, "getBuildInfo") : nullptr;
    }();
    return real ? real() : nullptr;
}
static DWORD WINAPI init(void*) {
    g_log = _wfopen((g_dir + L"mec_modern.log").c_str(), L"w");
    logf("mec_modern 1.0"); config_load();
    if (MH_Initialize() != MH_OK) { logf("MinHook failed"); return 0; }
    net_install();
    while (!GetModuleHandleW(L"d3d11.dll")) Sleep(20);
    logf("overlay: %s", overlay_install() ? "hooked" : "FAILED");
    settings_thread();
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) {
    if (r == DLL_PROCESS_ATTACH) {
        g_self = h; DisableThreadLibraryCalls(h);
        wchar_t p[MAX_PATH]; std::wstring s(p, GetModuleFileNameW(h, p, MAX_PATH)); g_dir = s.substr(0, s.find_last_of(L'\\') + 1);
        s.assign(p, GetModuleFileNameW(nullptr, p, MAX_PATH));
        if (!_wcsicmp(s.c_str() + s.find_last_of(L'\\') + 1, L"MirrorsEdgeCatalyst.exe"))
            if (HANDLE t = CreateThread(nullptr, 0, init, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
