# MEC Modern

A drop-in mod package for the PC version of **Mirror's Edge Catalyst**. It adds in-game controls for field of view, depth of field and frame rate, fixes the startup hang caused by the retired online server, and works alongside [Catalyst Clarity](https://github.com/eonflux7/catalyst-clarity), a separate mod that adds DLSS/DLAA.

You don't need to edit any `.cfg` files, and the game's executable is not modified.

## Features

Settings change live in game and are saved automatically.

### F7: Modern Settings (this project)

| Option | Default | Notes |
|---|---|---|
| Field of view override | Off | 50-120 degrees vertical. The menu also shows the horizontal equivalent. |
| Disable depth of field | On | |
| Frame rate limit | 150 | 60, 90, 120, 150, 180 or 240 FPS, "Uncapped" (1000), or the game's default (200) |
| Triple buffering | On | Only matters with V-sync |
| Show FPS | Off | |
| Full texture quality | On | Turns off the game's GPU memory restriction, which can lower texture quality |
| Billboard streaming stutter fix | On | May simplify distant animated billboards |

### F8: Catalyst Clarity (optional, separate download)

Replaces the game's TAA with NVIDIA DLSS or DLAA, with optional sharpening. If you install it with this package's installer, it starts with DLAA and 25% sharpening.

### Always on

Lookups of the retired game server (`winter15.gosredirector.ea.com`) fail immediately, so the game doesn't hang waiting for it. Other connections are left alone.

## Requirements

- Mirror's Edge Catalyst on Steam, version 1.0.3.47248. Other versions are untested.
- Windows 10 or 11, 64-bit
- PowerShell, for the install scripts
- For DLSS/DLAA only: Catalyst Clarity and an NVIDIA RTX graphics card. See the Catalyst Clarity page for its experimental AMD and Intel support.

You need your own copy of the game. The EA App and the game's copy protection work as normal; this mod does not bypass either.

## Install

1. Close the game.
2. Download and extract this package, keeping its folder structure.
3. **Optional, for DLSS/DLAA:** download [`catalyst-clarity-0.2.3.zip`](https://github.com/eonflux7/catalyst-clarity/releases/download/v0.2.3/catalyst-clarity-0.2.3.zip) and put it next to `install.ps1`. Don't extract or rename it. The installer checks its checksum and installs it for you.
4. Open PowerShell in the extracted folder and run:

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\install.ps1
   ```

   If the game isn't in the default Steam folder, add its location:

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\install.ps1 -Game "D:\SteamLibrary\steamapps\common\Mirrors Edge Catalyst"
   ```

5. Start the game from Steam and press **F7**. With Catalyst Clarity installed, **F8** opens its menu. Use one menu at a time.

A Steam repair or update may remove the mod. Run the same command to re-apply it; your settings are kept.

The installer backs up the original `Engine.BuildInfo_Win64_retail.dll`. It stops without changing anything if it doesn't recognise that file, if the Clarity zip's checksum is wrong, or if the zip is present but a different `dinput8.dll` is already installed.

To use another version of Catalyst Clarity, install it yourself by following its own instructions, and don't put its zip here.

## Uninstall

Close the game and run the command below. Add `-Game` if you used it to install.

```powershell
powershell -ExecutionPolicy Bypass -File .\uninstall.ps1
```

This restores the original file and deletes this mod's settings and log. Catalyst Clarity stays installed; add `-RemoveClarity` to remove version 0.2.3 with its settings and log.

## Recommended settings

- **Smoother mouse movement:** use a frame rate limit divisible by 30. PCGamingWiki reports uneven camera motion at other frame rates.
- **V-sync:** turn it off in the game's video settings if you want the F7 limit to control the frame rate.
- **Borderless and graphics quality:** use the game's own video settings.

## Known limitations

- The new options are in an overlay, not on the game's own settings page.
- "Uncapped" is a limit of 1000 FPS, because the engine has no unlimited setting.
- The FOV override may also affect cutscenes and how Faith's arms look.
- Online features are not restored, so achievements that depend on them remain unavailable.
- Testing so far is limited to one PC (RTX 4070 Ti SUPER, Windows 11, 2560x1440).

## Troubleshooting

Each mod writes a log to the game folder: `mec_modern.log` and `catalyst_clarity.log`. `mec_modern.log` is replaced at each launch, so copy it before restarting the game.

| Problem | Try |
|---|---|
| Menu says "Waiting for the game engine..." | Give it a minute. If it stays, check `mec_modern.log`. |
| An option is greyed out | The mod couldn't find that engine setting. Check `mec_modern.log`. |
| F7 is already in use | Close the game and change `menu_key` in `mec_modern.ini` to another [virtual-key code](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes) in decimal. |

## How it works

The game loads `Engine.BuildInfo_Win64_retail.dll` from its own folder. This mod takes that file's place and passes calls on to the original.

It finds settings by name using the Frostbite engine's own type information, then changes their values in memory. If a setting can't be found, its option stays inactive. The menu is drawn with Dear ImGui on the game's Direct3D 11 output.

## Building

The source is in `src`. You need:

- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (built with release 20261215, UCRT, x86_64)
- [Dear ImGui](https://github.com/ocornut/imgui) (built with 1.91.9), including its Win32 and DX11 backends
- [MinHook](https://github.com/TsudaKageyu/minhook)

1. Compile the four `.cpp` files in `src`, ImGui's core files and its two backends as C++20, with `IMGUI_IMPL_WIN32_DISABLE_GAMEPAD` defined.
2. Compile MinHook's C files: `buffer.c`, `hook.c`, `trampoline.c` and `hde/hde64.c`.
3. Link everything as a static 64-bit DLL named `Engine.BuildInfo_Win64_retail.dll`, with:

   ```text
   -shared -static -s -lws2_32 -ld3dcompiler_47 -ldwmapi -lgdi32 -luser32 -limm32
   ```

## Credits

- [Catalyst Clarity](https://github.com/eonflux7/catalyst-clarity) by eonflux7: DLSS/DLAA, downloaded separately (MIT)
- [MECMP](https://github.com/CodeNameMeteor/mecmp) by CodeNameMeteor: engine type information research (MIT)
- [Offline Loading Fix](https://github.com/xpawelsky/me-catalyst-offline-menu-fix) by xpawelsky: the approach behind the startup fix (MIT)
- [Dear ImGui](https://github.com/ocornut/imgui) (MIT) and [MinHook](https://github.com/TsudaKageyu/minhook) (BSD 2-Clause)
- [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Mirror%27s_Edge_Catalyst): documentation of the game's problems and fixes

Most of this project's code was written with AI assistance (Claude).

## License

This project is under the [MIT License](LICENSE). Licenses for the libraries built into the DLL are in `licenses`. Catalyst Clarity and the NVIDIA DLSS runtime it includes are not part of this repository and have their own licenses.

## Disclaimer

This is an unofficial project, not affiliated with or endorsed by Electronic Arts, DICE, Valve or NVIDIA. All trademarks belong to their owners. Use it at your own risk.
