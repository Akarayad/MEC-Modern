// F7 menu, drawn with Dear ImGui on the game's own swap chain. Coexists with Catalyst Clarity's F8 menu.
#include "common.h"
#include <d3d11.h>
#include <dxgi.h>
#include <atomic>
#include <mutex>
#include "MinHook.h"
#include "imgui.h"
#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"
using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using ResizeFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
static PresentFn o_present; static ResizeFn o_resize;
static std::recursive_mutex g_mx;
static IDXGISwapChain* g_sc; static ID3D11Device* g_dev; static ID3D11DeviceContext* g_ctx; static ID3D11RenderTargetView* g_rtv;
static HWND g_wnd; static WNDPROC g_proc; static std::atomic<bool> g_open; static std::atomic<long> g_dx, g_dy; static std::atomic<int> g_wheel;
static BOOL(WINAPI* o_scp)(int, int); static BOOL(WINAPI* o_clip)(const RECT*); static BOOL(WINAPI* o_gcp)(LPPOINT);
static POINT g_frozen; static RECT g_clip; static bool g_clipped, g_warped;
static BOOL WINAPI h_scp(int x, int y) { if (!g_open) return o_scp(x, y); g_frozen = {x, y}; g_warped = true; return TRUE; }
static BOOL WINAPI h_clip(const RECT* r) { if (!g_open) return o_clip(r); g_clipped = r; if (r) g_clip = *r; return TRUE; }
static BOOL WINAPI h_gcp(LPPOINT p) { if (!g_open || !p) return o_gcp(p); *p = g_frozen; return TRUE; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_open) {
        if (m == WM_INPUT) {
            RAWINPUT r; UINT n = sizeof r;
            if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) != (UINT)-1 && r.header.dwType == RIM_TYPEMOUSE) {
                if (!(r.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) { g_dx += r.data.mouse.lLastX; g_dy += r.data.mouse.lLastY; }
                if (r.data.mouse.usButtonFlags & RI_MOUSE_WHEEL) g_wheel += (short)r.data.mouse.usButtonData;
            }
            return DefWindowProcW(h, m, w, l);
        }
        // Key/button releases still reach the game, so nothing stays held down.
        if (m == WM_KEYUP || m == WM_SYSKEYUP || m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP) return CallWindowProcW(g_proc, h, m, w, l);
        if ((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || (m >= WM_KEYFIRST && m <= WM_KEYLAST)) return 0;
    }
    return CallWindowProcW(g_proc, h, m, w, l);
}
static void set_open(bool on) {
    if (on == g_open) return;
    if (on) { o_gcp(&g_frozen); g_warped = false; RECT c{}; GetClipCursor(&c); g_clip = c;
        g_clipped = c.right - c.left < GetSystemMetrics(SM_CXVIRTUALSCREEN) || c.bottom - c.top < GetSystemMetrics(SM_CYVIRTUALSCREEN);
        g_dx = g_dy = 0; g_wheel = 0; g_open = true; o_clip(nullptr); }
    else { g_open = false; if (g_warped) o_scp(g_frozen.x, g_frozen.y); o_clip(g_clipped ? &g_clip : nullptr); config_save(); }
}
static void feed() {  // polled, because the game may use raw input, legacy messages or both
    static POINT last{-1, -1}; static float x = 300, y = 300; auto& io = ImGui::GetIO();
    POINT p; o_gcp(&p); ScreenToClient(g_wnd, &p); long dx = g_dx.exchange(0), dy = g_dy.exchange(0);
    if (p.x != last.x || p.y != last.y) { x = (float)p.x; y = (float)p.y; last = p; } else { x += dx; y += dy; }
    x = std::min(std::max(x, 0.f), io.DisplaySize.x - 1); y = std::min(std::max(y, 0.f), io.DisplaySize.y - 1);
    io.AddMousePosEvent(x, y);
    auto d = [](int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; };
    io.AddMouseButtonEvent(0, d(VK_LBUTTON)); if (int w = g_wheel.exchange(0)) io.AddMouseWheelEvent(0, w / 120.f);
    static const struct { int vk; ImGuiKey k; } K[] = {{VK_UP, ImGuiKey_UpArrow}, {VK_DOWN, ImGuiKey_DownArrow}, {VK_LEFT, ImGuiKey_LeftArrow}, {VK_RIGHT, ImGuiKey_RightArrow}, {VK_SPACE, ImGuiKey_Space}, {VK_RETURN, ImGuiKey_Enter}};
    for (auto& k : K) io.AddKeyEvent(k.k, d(k.vk));
}
static void tip(const char* t) { if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", t); }
static void menu() {
    auto& c = g_cfg; auto& io = ImGui::GetIO(); ImGui::SetNextWindowPos({60, 60}, ImGuiCond_FirstUseEver);
    ImGui::Begin("Mirror's Edge Catalyst - Modern Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
    if (!settings_ready()) ImGui::TextColored({1, .7f, .2f, 1}, "Waiting for the game engine...");
    ImGui::SeparatorText("Camera");
    ImGui::Checkbox("Override field of view", &c.fovOn);
    ImGui::BeginDisabled(!c.fovOn); ImGui::SetNextItemWidth(320); ImGui::SliderFloat("Vertical FOV", &c.fov, 50, 120, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    float hf = 2 * atanf(tanf(c.fov * 3.14159265f / 360) * io.DisplaySize.x / std::max(io.DisplaySize.y, 1.f)) * 180 / 3.14159265f;
    ImGui::Text("= %.0f horizontal on this screen", hf); ImGui::EndDisabled();
    ImGui::BeginDisabled(!dof_ready()); ImGui::Checkbox("Disable depth of field", &c.dofOff); ImGui::EndDisabled();
    ImGui::SeparatorText("Frame rate");
    static const int caps[] = {0, 60, 90, 120, 150, 180, 240, 1000}; static const char* names[] = {"Game default (200)", "60", "90", "120", "150", "180", "240", "Uncapped (1000)"};
    int cur = 0; for (int i = 0; i < 8; ++i) if (caps[i] == c.fpsCap) cur = i;
    ImGui::SetNextItemWidth(320); if (ImGui::Combo("Limit", &cur, names, 8)) c.fpsCap = caps[cur];
    tip("Mouse movement is smoothest at multiples of 30.");
    ImGui::Checkbox("Triple buffering (V-sync)", &c.tripleBuffer); ImGui::Checkbox("Show FPS", &c.showFps);
    ImGui::SeparatorText("Textures and stutter");
    ImGui::Checkbox("Full texture quality (no GPU memory limit)", &c.fullTextures);
    ImGui::BeginDisabled(!billboard_ready()); ImGui::Checkbox("Billboard streaming stutter fix", &c.billboardFix); ImGui::EndDisabled();
    tip("May simplify distant animated billboards.");
    ImGui::Separator(); ImGui::Text("%.0f FPS   |   F8: DLSS / sharpness", io.Framerate); ImGui::End();
}
static void drop_rtv() { if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; } }
static bool setup(IDXGISwapChain* s) {
    DXGI_SWAP_CHAIN_DESC d; if (FAILED(s->GetDesc(&d)) || !IsWindowVisible(d.OutputWindow)) return false;
    if (FAILED(s->GetDevice(__uuidof(ID3D11Device), (void**)&g_dev))) return false;
    g_dev->GetImmediateContext(&g_ctx); g_wnd = d.OutputWindow; g_sc = s;
    ImGui::CreateContext(); auto& io = ImGui::GetIO(); io.IniFilename = nullptr; io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NoMouseCursorChange;
    ImGui::StyleColorsDark(); float k = std::max(1.f, d.BufferDesc.Height / 1080.f); ImGui::GetStyle().ScaleAllSizes(k); io.FontGlobalScale = k * 1.15f;
    ImGui_ImplWin32_Init(g_wnd); ImGui_ImplDX11_Init(g_dev, g_ctx);
    g_proc = (WNDPROC)SetWindowLongPtrW(g_wnd, GWLP_WNDPROC, (LONG_PTR)proc);
    logf("overlay: ready %ux%u windowed=%d", d.BufferDesc.Width, d.BufferDesc.Height, d.Windowed); return true;
}
static HRESULT STDMETHODCALLTYPE h_present(IDXGISwapChain* s, UINT sync, UINT fl) {
    if (!(fl & DXGI_PRESENT_TEST)) {
        std::lock_guard l(g_mx); settings_apply();
        if ((g_sc || setup(s)) && s == g_sc) {
            static bool was; bool now = GetForegroundWindow() == g_wnd && (GetAsyncKeyState(g_cfg.menuKey) & 0x8000);
            if (now && !was) set_open(!g_open); was = now;
            if (g_open || g_cfg.showFps) {
                if (!g_rtv) { ID3D11Texture2D* t; if (SUCCEEDED(s->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&t))) { g_dev->CreateRenderTargetView(t, nullptr, &g_rtv); t->Release(); } }
                if (g_rtv) {
                    ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); auto& io = ImGui::GetIO(); io.MouseDrawCursor = g_open; if (g_open) feed();
                    ImGui::NewFrame(); if (g_open) menu();
                    if (g_cfg.showFps) { char b[32]; snprintf(b, 32, "%.0f FPS", io.Framerate); ImGui::GetForegroundDrawList()->AddText({12, 10}, 0xff40ff40, b); }
                    ImGui::Render(); ID3D11RenderTargetView* old[8]; ID3D11DepthStencilView* dsv; g_ctx->OMGetRenderTargets(8, old, &dsv);
                    g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); g_ctx->OMSetRenderTargets(8, old, dsv);
                    for (auto* o : old) if (o) o->Release(); if (dsv) dsv->Release();
                }
            }
        }
    }
    return o_present(s, sync, fl);
}
static HRESULT STDMETHODCALLTYPE h_resize(IDXGISwapChain* s, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl) {
    { std::lock_guard l(g_mx); if (s == g_sc) drop_rtv(); }
    return o_resize(s, n, w, h, f, fl);
}
bool overlay_install() {
    auto mk = (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)(void*)GetProcAddress(GetModuleHandleW(L"d3d11.dll"), "D3D11CreateDeviceAndSwapChain"); if (!mk) return false;
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPEDWINDOW, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
    DXGI_SWAP_CHAIN_DESC d{}; d.BufferCount = 1; d.BufferDesc = {16, 16, {0, 0}, DXGI_FORMAT_R8G8B8A8_UNORM}; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.OutputWindow = w; d.SampleDesc.Count = 1; d.Windowed = TRUE;
    IDXGISwapChain* s = nullptr; ID3D11Device* v = nullptr; HRESULT hr = mk(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &s, &v, nullptr, nullptr);
    bool ok = false;
    if (SUCCEEDED(hr)) { void** vt = *(void***)s; void *p = vt[8], *r = vt[13], *t;
        ok = MH_CreateHook(p, (void*)h_present, (void**)&o_present) == MH_OK && MH_CreateHook(r, (void*)h_resize, (void**)&o_resize) == MH_OK
          && MH_CreateHookApiEx(L"user32", "SetCursorPos", (void*)h_scp, (void**)&o_scp, &t) == MH_OK && MH_CreateHookApiEx(L"user32", "ClipCursor", (void*)h_clip, (void**)&o_clip, &t) == MH_OK
          && MH_CreateHookApiEx(L"user32", "GetCursorPos", (void*)h_gcp, (void**)&o_gcp, &t) == MH_OK && MH_EnableHook(MH_ALL_HOOKS) == MH_OK;
        s->Release(); v->Release(); }
    DestroyWindow(w); return ok;
}
