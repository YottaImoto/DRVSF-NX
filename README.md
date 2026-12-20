<div align="center">

# DRVSF-NX

### Xbox 360 static recompilation of Driver: San Francisco for Nintendo Switch

The Xbox 360 release of **Driver: San Francisco**, lifted instruction by instruction to C++ with
[ReXGlue](https://github.com/rexglue/rexglue-sdk) and running natively on the Switch, drawn by the Renut renderer on
deko3d.

![Switch](https://img.shields.io/badge/Nintendo%20Switch-homebrew-E60012?logo=nintendoswitch&logoColor=white)
![Xbox 360](https://img.shields.io/badge/Xbox%20360-recompiled-107C10?logo=xbox&logoColor=white)
![deko3d](https://img.shields.io/badge/GPU-deko3d-5C2D91)
![Version](https://img.shields.io/badge/version-1.0.0-blue)
![Status](https://img.shields.io/badge/status-playable-brightgreen)

[Features](#-features) · [Status](#-status) · [Performance](#-performance) · [Your copy of the game](#-your-copy-of-the-game) · [Installing](#-installing) · [Controls](#-controls) · [Building](#%EF%B8%8F-building) · [Credits](#-credits) · [Legal](#%EF%B8%8F-legal)

</div>

---

> [!IMPORTANT]
> **No game data is included.** You need your own copy of the Xbox 360 game. The recompiled code and the shader
> packages are made from it.

## ✨ Features

- **Native code**: the retail executable (`Default.xex`) recompiled to AArch64 with ReXGlue on its Switch SDK
  (devkitA64, libnx), built with **PGO + LTO**, `SASRT_HOT_IN_PLACE`, and 4-core support (`mask 0xF` via forwarder
  NPDM).
- **Native renderer**: the game's Direct3D 9 calls drawn by Renut on **deko3d**, the Switch's low-level Maxwell GPU
  API, with shaders translated ahead of time, a prebuilt DKSH variant cache (`deko3d_shaders.bin`,
  `pipeline_list.bin`), and a 16,384-entry `.bss` fast pipeline cache.
- **Visual pipeline & live Display menu**: native 720p handheld with hardware **MSAA 2x** and **FXAA** (anti-shimmer
  tuning), optional SMAA / AMD FSR 1 / CAS / Clarity / Dynamic Resolution, and live **Vignette** & **Film Grain**
  toggles in the port's menu.
- **Hand-written ARM64 / NEON CPU hooks** (`app/src/cpu/dsf_native_hooks.cpp`): render-state touched-slot delta engine,
  frustum AABB culling, LZX decompression, 2D road/collision BSP queries, AI trajectory planner with configurable
  budget (`dsf_ai_fp_iters`, `dsf_ai_cand_limit`, `dsf_ai_extra_variants`), and Wwise DSP (4-band resonant filter,
  4-channel FDN reverb / Hadamard diffuser, RTPC curves, resampler).
- **Audio & video**: Wwise switched natively from 5.1 to 2.0 stereo (`CAkSinkXBox360::Init`), 64 MB XMA decoded-frame
  cache (`0` evictions), and Bink video playback with read-ahead.
- **Fast city streaming**: 128 MB file I/O range cache (eliminating small SD card rereads during open-world driving)
  and a 320 MB GPU stream cache.
- **Fixes for the Switch**: full-screen glare and tire-smoke rendering fixes, first-person cockpit 3D view fix, 16:9
  presentation scaling, and upstream `renut_nx_ultimate_base` optimizations (codegen batch 8, VFS log throttle,
  first-touch guest memory commit, `.bss` pipeline table).

## 📊 Status

| Area | State |
| --- | --- |
| Boot, menus, intro & Bink videos | ✅ Work on the console |
| Gameplay | ✅ Playable: open-world San Francisco, Shift, missions, cockpit & chase cameras, saves and loads |
| Rendering | ✅ Correct 3D picture at 720p MSAA 2x + FXAA; glare, tire smoke, and cockpit view fixed; live Vignette & Film Grain toggles |
| Audio and music | ✅ Works; clean native 2.0 stereo Wwise mix + 64 MB XMA frame cache |
| Performance | ✅ ~50–60 fps near stock (`1224/460/1600`); **more-or-less stable 60 fps with `1581/537/1600` OC**; locked 60.0 fps at higher OC |
| Loading & streaming | ✅ Smooth open-world streaming (128 MB I/O range cache + 320 MB GPU stream cache) |

## 🚀 Performance

Measured on real Nintendo Switch hardware in handheld mode (720p, MSAA 2x, FXAA, 4 cores unlocked via forwarder):

| Clocks (CPU / GPU / RAM) | Measured Performance | Notes |
| --- | --- | --- |
| `1224 / 460.8 / 1600 MHz` | ~50–60 fps (~2.5–3.2 W) | Good battery life; dips in dense traffic / heavy intersections |
| **`1581 / 537.6 / 1600 MHz`** | **~60 fps (~5.5 W avg)** | **Recommended overclock for more-or-less stable 60 fps** |
| `1785–1963 / 768+ / 1600+ MHz` | Locked 60.0 fps | Full headroom on both CPU and GPU |

> [!TIP]
> For **more-or-less stable 60 fps** in handheld mode, use **`1581 MHz CPU / 537 MHz GPU / 1600 MHz RAM`** (via
> `sys-clk` / `Horizon OC`) together with a 4-core NSP forwarder — average battery draw at these clocks is around
> **5.5 W**. If you prefer lower clocks and flat frame pacing, you can set `frame_cap = "45"` or `"30"` in
> `drvsf-nx.toml` (or in the in-game menu).

## 💿 Your copy of the game

The recompiled code is made from one build of the game, and the game's data sections are loaded from your `Default.xex`
at start, so both must be the same build:

| | |
| --- | --- |
| Title ID | `5553087E` |
| Media ID | `24746DEA` |

Dumps of other regions work when their executable is the same build (texts, voices, and locale packs are read from your
own files).

## 📦 Installing

You need a Switch with custom firmware (Atmosphère).

1. Extract the release archive to the root of your SD card. It provides `sdmc:/switch/drvsf-nx/` with `drvsf-nx.nro`,
   `drvsf-nx.toml` (optional: defaults are built into the NRO), and the precompiled shader caches
   `deko3d_shaders.bin`, `deko3d_shaders.bin.idx`, and `pipeline_list.bin`.
2. Copy the extracted files from your Xbox 360 copy of *Driver: San Francisco* (`Default.xex`, `Install/`, `Locale/`,
   `media/`) into `sdmc:/switch/drvsf-nx/game_root/`.
3. Launch **Driver: San Francisco** through a **4-core NSP forwarder** (recommended for best performance) or via title
   override (holding **R** while launching an installed game). **Album/applet mode does not provide enough memory.**

```
sdmc:/switch/drvsf-nx/
├── drvsf-nx.nro
├── drvsf-nx.toml
├── deko3d_shaders.bin
├── deko3d_shaders.bin.idx
├── pipeline_list.bin
└── game_root/
    ├── Default.xex
    ├── Install/
    ├── Locale/
    └── media/
```

Useful settings in `drvsf-nx.toml`:
- `banjo_show_fps = true` — on-screen FPS counter.
- `dsf_vignette = false` / `dsf_film_grain = false` — disable screen vignette and film grain (also toggleable live in
  the in-game menu).
- `dsf_ai_fp_iters = 2` / `dsf_ai_cand_limit = 4` — AI trajectory planner CPU budget (`5` / `6` = original Xbox 360).
- `log_level = "info"` with `log_file_writer = true` — writes diagnostic logs to `logs/` for bug reports (off by
  default in release for maximum performance).

## 🎮 Controls

The game's buttons follow the Xbox 360 layout by letter (Switch **A** = Xbox **A**; set `input_xbox_layout = true` in
`drvsf-nx.toml` to map by physical position instead). Port shortcuts:

| Buttons | Action |
| --- | --- |
| `A + B + X + Y + L + R` | Open the port's menu (**Display**, **Controls**, **Buttons**, **System**, **Achievements**); `+` closes it (shortcut configurable under System) |
| `ZL + ZR + Right` | Achievements list (press again to close) |
| `L + R + ZR` | Switch controller applet (connect or reorder controllers) |

## 🛠️ Building

Windows with WSL (Ubuntu), Docker with the `devkitpro/devkita64` image, Python 3, and your own copy of the game.

1. Place `Default.xex` (as `default.xex`) in `app/assets/` (referenced by `app/renut_manifest.toml`).
2. Generate and post-process the recompiled code (`tools/codegen.ps1`, `tools/post_codegen.py`, and
   `tools/codegen_batch8.py`); codegen also writes `out/renut_image.bin`.
3. Translate and package the Xenos shaders (XenosRecomp, SPIRV-Cross, and patched `uam`) into `deko3d_glsl.bin` and the
   DKSH cache `deko3d_shaders.bin`.
4. Build the Switch NRO with `devkitpro/devkita64` (standard LTO or 2-stage PGO+LTO using the profiles in
   `pgo-inplace/`).

The renderer, SDK, and optimization pipeline are documented in [docs/](docs/) ([docs/building.md](docs/building.md)).

## 🙏 Credits

- **Ubisoft Reflections and Ubisoft** — creators of *Driver: San Francisco* (2011). This is an unofficial, fan-made
  port with no affiliation.
- **[ChanseyIsTheBest](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)** — `renut_nx_ultimate_base` and the
  sibling Xbox 360 Switch ports (`banjo-nx`, `katamari-nx`, `sa2-nx`, `sasrt-nx`, `blur-nx`, `kameo-nx`, `halo3-nx`,
  `vivapinata-nx`, `rr6-nx`, `pgr3-nx`, `pgr4-nx`, ...).
- **[BanhMi93P](https://github.com/BanhMi93P)** — `sleeping-dogs-nx`, `deadpool-nx`, `spacemarine-nx`: renderer fixes,
  Wwise/Switch optimizations, and frame diagnostics.
- **[Tom Clay](https://github.com/rexglue/rexglue-sdk)** — the ReXGlue SDK, built on the work of the
  **[Xenia](https://xenia.jp)** team.
- **[masterspike52](https://github.com/masterspike52/reNut)** — reNut's Direct3D-level renderer.
- **[StevensND](https://github.com/StevensND/nfsmw-nx)** — `nfsmw-nx`: the Switch layer of the SDK and profiling tools.
- **[nebadasSwifty](https://github.com/nebadasSwifty/masseffect-nx)** — `masseffect-nx`;
  **[CypherNoodle](https://github.com/CypherNoodle/FNV-NX)** — `FNV-NX`.
- **[hedge-dev](https://github.com/hedge-dev/XenosRecomp)** — XenosRecomp, the Xenos shader translator.
- **[renderbag](https://github.com/renderbag/plume)** — plume; **[fincs](https://github.com/fincs)** —
  [deko3d](https://github.com/devkitPro/deko3d) and [uam](https://github.com/devkitPro/uam).
- **[devkitPro](https://devkitpro.org) and [switchbrew](https://github.com/switchbrew/libnx)** — devkitA64 and libnx.

## ⚖️ Legal

Unofficial fan project with no affiliation to Ubisoft, Ubisoft Reflections, Microsoft, or Nintendo. "Driver" and
"Driver: San Francisco" are trademarks of their respective owners. You must provide your own legally obtained copy of
the game; this repository contains no game files and no code generated from the game. Running homebrew requires custom
firmware, which violates Nintendo's terms and can get a console banned.

The port code is provided under the GPL-3.0 license, like the ports it builds on; the SDK retains its BSD-3-Clause
license.
