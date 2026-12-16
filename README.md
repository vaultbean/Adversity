# Adversity Framework

A framework for creating player hardship mods. 

## Requirements

- [Visual Studio 2022](https://visualstudio.microsoft.com/) (or Build Tools) with *Desktop development with C++*
- [xmake](https://xmake.io/) 3.0 or newer
- [Git](https://git-scm.com/downloads)

Third-party packages (yaml-cpp, nlohmann_json, magic_enum, and CommonLibSSE-NG's own dependencies) are downloaded by xmake on first build.

## User Requirements

- [Address Library for SKSE](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
  - Needed for SSE/AE
- [VR Address Library for SKSEVR](https://www.nexusmods.com/skyrimspecialedition/mods/58101)
  - Needed for VR

## Clone and Build

```
git clone https://github.com/ponzipyramid/AdversityFramework.git --recursive
cd AdversityFramework
xmake
```

The first run asks to install packages; pass `-y` to accept. The default mode is `releasedbg`; use `xmake f -m debug` for a debug build.
Output lands in `build/windows/x64/<mode>/`.

### Deploying

Set `XSE_TES5_MODS_PATH` (a mod manager's mods folder; the plugin goes into `<path>/AdversityFramework`) or `XSE_TES5_GAME_PATH` (the game folder; the plugin goes into `Data`), then run:

```
xmake install
```

### Visual Studio project

```
xmake project -k vsxmake
```
