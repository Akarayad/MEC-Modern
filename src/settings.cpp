// Finds Frostbite settings by class and field name through the engine's own reflection data, then the live
// objects through its {TypeInfo*, instance} registry. Any mismatch leaves that option off.
#include "common.h"
#include <atomic>
#include <cstring>
#include <map>
#include <vector>
constexpr uintptr_t kTypeList = 0x215d028;  // RVA, build 1.0.3.47248
struct Cls { const char* name; uintptr_t ti = 0, def = 0; std::map<std::string, uint32_t> off; std::atomic<uintptr_t> live{0}; };
static Cls C[] = {{"GameRenderSettings"}, {"GameTimeSettings"}, {"GlobalPostProcessSettings"},
                  {"LinearMediaBillboardSettings"}, {"Dx11DisplaySettings"}, {"BaseDisplaySettings"}};
enum { REND, TIME, POST, BILL, DX11, BASE, N };
static uintptr_t B, E;
static std::string str(uintptr_t a) { char b[80] = {}; for (int i = 0; i < 79; ++i) if (!safe_read(a + i, b + i, 1) || !b[i]) break; b[79] = 0; return b; }
static bool type_ok(uintptr_t inst, uintptr_t ti) {  // vtable[0] is "lea rax,[TypeInfo]; ret"
    auto vt = rd<uintptr_t>(inst); if (vt < B || vt >= E) return false;
    auto f = rd<uintptr_t>(vt); if (f < B || f >= E) return false;
    uint8_t c[8]; if (!safe_read(f, c, 8) || c[0] != 0x48 || c[1] != 0x8d || c[2] != 5 || c[7] != 0xc3) return false;
    int32_t d; memcpy(&d, c + 3, 4); return f + 7 + d == ti;
}
static bool load_types() {
    int n = 0, found = 0;
    for (uintptr_t t = rd<uintptr_t>(B + kTypeList); t && n < 50000; t = rd<uintptr_t>(t + 8), ++n) {
        auto d = rd<uintptr_t>(t); if (!d) continue;
        std::string nm = str(rd<uintptr_t>(d));
        for (auto& c : C) if (!c.ti && nm == c.name) {
            c.off.clear(); auto fa = rd<uintptr_t>(d + 0x20 + 0x18 * 0); int fc = rd<uint16_t>(d + 0x1a);
            for (int s : {0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x50}) {
                fa = rd<uintptr_t>(d + s); std::map<std::string, uint32_t> m; bool ok = fa != 0;
                for (int i = 0; ok && i < fc; ++i) {
                    std::string f = str(rd<uintptr_t>(fa + i * 0x18)); ok = f.size() > 1 && isalpha((unsigned char)f[0]);
                    m[f] = rd<uint16_t>(fa + i * 0x18 + 10);
                }
                if (ok && fc) { c.off = m; break; }
            }
            c.ti = t; ++found;
        }
    }
    if (n < 5000 || found < N) { for (auto& c : C) c.ti = 0; return false; }
    logf("settings: %d engine types", n);
    for (auto& c : C) logf("  %s: %zu fields", c.name, c.off.size());
    return true;
}
static bool all_live() { for (int i = 0; i < BASE; ++i) if (!C[i].live) return false; return true; }
static void find_live() {
    for (auto& c : C) c.def = rd<uintptr_t>(c.ti + 0x20);
    constexpr size_t S = 4 << 20; static std::vector<uint64_t> buf(S / 8);
    auto own = (uintptr_t)buf.data(); MEMORY_BASIC_INFORMATION m;
    for (uintptr_t a = 0x10000; a < 0x7fff00000000 && !all_live() && VirtualQuery((void*)a, &m, sizeof m); a = (uintptr_t)m.BaseAddress + m.RegionSize) {
        auto rb = (uintptr_t)m.BaseAddress;
        if (m.State != MEM_COMMIT || (m.Protect != PAGE_READWRITE && m.Protect != PAGE_EXECUTE_READWRITE) || (rb >= B && rb < E) || (own >= rb && own < rb + m.RegionSize)) continue;
        for (size_t o = 0; o < m.RegionSize && !all_live(); o += S) {
            size_t n = std::min(S, m.RegionSize - o); if (!safe_read(rb + o, buf.data(), n)) continue;
            for (size_t i = 0; i + 1 < n / 8; ++i) {
                uint64_t v = buf[i]; if (v < B || v >= E) continue;
                for (int k = 0; k < BASE; ++k) if (v == C[k].ti && !C[k].live) {
                    uintptr_t p = buf[i + 1];
                    if (p > 0xffff && p != C[k].def && (p < B || p >= E) && type_ok(p, C[k].ti)) { C[k].live = p; logf("  live %s at %p", C[k].name, (void*)p); }
                }
            }
        }
    }
}
void settings_thread() {
    B = (uintptr_t)GetModuleHandleW(nullptr);
    auto nt = (IMAGE_NT_HEADERS*)(B + ((IMAGE_DOS_HEADER*)B)->e_lfanew); E = B + nt->OptionalHeader.SizeOfImage;
    for (int i = 0; i < 600 && !load_types(); ++i) Sleep(500);
    if (!C[REND].ti) { logf("settings: engine types not found, options inactive"); return; }
    for (int i = 0; i < 60 && !all_live(); ++i) { find_live(); if (!all_live()) Sleep(3000); }
    logf("settings: %s", all_live() ? "all ready" : "some options unavailable");
}
// Remembers the game's value the first time a field is overridden, so switching an option off restores it.
struct Saved { bool on = false; uint32_t v = 0; };
template <class T> static T* field(int k, const char* f) {
    uintptr_t p = C[k].live; int o = k;
    if (!p) return nullptr;
    auto it = C[o].off.find(f); if (it == C[o].off.end()) { if (k != DX11) return nullptr; it = C[BASE].off.find(f); if (it == C[BASE].off.end()) return nullptr; }
    return (T*)(p + it->second);
}
template <class T> static void force(T* p, bool on, T v, Saved& s) {
    if (!p) return;
    if (on) { if (!s.on) { memcpy(&s.v, p, sizeof(T)); s.on = true; } if (*p != v) *p = v; }
    else if (s.on) { memcpy(p, &s.v, sizeof(T)); s.on = false; }
}
void settings_apply() {
    static bool ready; if (!ready && !(ready = C[REND].live && C[TIME].live)) return;
    auto& c = g_cfg; static Saved s[9];
#define F(T, k, n) ([] { static T* p; if (!p) p = field<T>(k, n); return p; }())
    force(F(float, REND, "ForceFov"), c.fovOn, c.fov, s[0]);
    force(F(float, TIME, "MaxVariableFps"), c.fpsCap > 0, (float)c.fpsCap, s[1]);
    force(F(int, POST, "ForceDofEnable"), c.dofOff, 0, s[2]);
    force(F(uint8_t, REND, "ClampGpuMemory"), c.fullTextures, (uint8_t)0, s[3]);
    force(F(uint8_t, BILL, "StreamingEnable"), c.billboardFix, (uint8_t)0, s[4]);
    force(F(uint8_t, BILL, "DownscaleOnOverloadEnable"), c.billboardFix, (uint8_t)0, s[5]);
    force(F(uint8_t, BILL, "LODBlendingEnable"), c.billboardFix, (uint8_t)0, s[6]);
    force(F(uint8_t, DX11, "TripleBufferingEnable"), !c.tripleBuffer, (uint8_t)0, s[7]);
}
bool settings_ready() { return C[REND].live && C[TIME].live; }
bool dof_ready() { return C[POST].live; }
bool billboard_ready() { return C[BILL].live; }
