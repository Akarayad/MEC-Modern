// The game's matchmaking redirector was retired in 2023; waiting for it hangs startup. Only that host is
// refused. EA App, licensing and every other connection are left alone.
#include "common.h"
#include <ws2tcpip.h>
#include "MinHook.h"
static decltype(&getaddrinfo) o_a; static decltype(&GetAddrInfoW) o_w; static decltype(&gethostbyname) o_h;
static const char kHost[] = "winter15.gosredirector.ea.com";
static bool dead(const char* s) { return s && !_stricmp(s, kHost); }
static int WSAAPI h_a(PCSTR n, PCSTR s, const ADDRINFOA* h, PADDRINFOA* r) {
    if (!dead(n)) return o_a(n, s, h, r);
    logf("offline: refused %s", n); if (r) *r = nullptr; WSASetLastError(WSAHOST_NOT_FOUND); return WSAHOST_NOT_FOUND;
}
static int WSAAPI h_w(PCWSTR n, PCWSTR s, const ADDRINFOW* h, PADDRINFOW* r) {
    char b[128] = {}; if (n) WideCharToMultiByte(CP_UTF8, 0, n, -1, b, 127, nullptr, nullptr);
    if (!dead(b)) return o_w(n, s, h, r);
    logf("offline: refused %s", b); if (r) *r = nullptr; WSASetLastError(WSAHOST_NOT_FOUND); return WSAHOST_NOT_FOUND;
}
static hostent* WSAAPI h_h(const char* n) {
    if (!dead(n)) return o_h(n);
    logf("offline: refused %s", n); WSASetLastError(WSAHOST_NOT_FOUND); return nullptr;
}
void net_install() {
    LoadLibraryW(L"ws2_32.dll");
    int ok = 0; void* t;
    ok += MH_CreateHookApiEx(L"ws2_32", "getaddrinfo", (void*)h_a, (void**)&o_a, &t) == MH_OK && MH_EnableHook(t) == MH_OK;
    ok += MH_CreateHookApiEx(L"ws2_32", "GetAddrInfoW", (void*)h_w, (void**)&o_w, &t) == MH_OK && MH_EnableHook(t) == MH_OK;
    ok += MH_CreateHookApiEx(L"ws2_32", "gethostbyname", (void*)h_h, (void**)&o_h, &t) == MH_OK && MH_EnableHook(t) == MH_OK;
    logf("offline: %d/3 lookup hooks installed", ok);
}
