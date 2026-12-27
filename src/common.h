#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
void logf(const char* fmt, ...);
extern std::wstring g_dir;

struct Config {
    bool fovOn = false;      float fov = 75;        // vertical degrees
    bool dofOff = true;      int fpsCap = 150;      // 0 = game default
    bool fullTextures = true, billboardFix = true, tripleBuffer = true, showFps = false;
    int menuKey = VK_F7;
};
extern Config g_cfg;
void config_load(); void config_save();

void net_install();                 // offline.cpp: fail fast for the retired game server only
void settings_thread();             // settings.cpp: resolves engine settings by name
void settings_apply();              // every frame, writes only values that differ
bool settings_ready(); bool dof_ready(); bool billboard_ready();
bool overlay_install();             // overlay.cpp
bool safe_read(uintptr_t a, void* out, size_t n);
template <class T> T rd(uintptr_t a) { T v{}; safe_read(a, &v, sizeof v); return v; }
