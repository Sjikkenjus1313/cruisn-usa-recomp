# Cruis'n USA Recomp (v0.1.0 Alpha)

An unofficial static recompilation of **Cruis'n USA** (Nintendo 64, USA Rev 2 / v1.2) for native **Windows (x64)** and **Linux (x64)**, using [N64Recomp](https://github.com/N64Recomp/N64Recomp), SDL2, and Mupen64Plus RSP-HLE audio.

> **Legal Notice:** This repository contains **no copyrighted game code, ROM images, textures, audio, or assets**. You must provide your own legally obtained **Cruis'n USA (USA) (Rev 2)** `.z64` cartridge image to build and play.

---

## Supported ROM

- **Title:** Cruis'n USA (USA) (Rev 2 / v1.2), big-endian `.z64` format (`8,388,608` bytes)
- **Expected SHA-256:** `86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6`

---

## Requirements

### Common
- **Python 3.11+**
- **C/C++17 compiler** (`g++` / `gcc`) and **SDL2** development headers
- **N64Recomp** built from upstream commit `ffb39cdad1da5de07eaaa48bd1db4a89a7986771`

### Linux (Ubuntu / Debian)
```bash
sudo apt update
sudo apt install build-essential cmake ninja-build git python3 libsdl2-dev
```

### Windows (MSYS2 UCRT64)
Install [MSYS2](https://www.msys2.org/) and open the **MSYS2 UCRT64** shell:
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
                   mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2 \
                   git python
```

---

## Step 1: Build N64Recomp (one-time)

```bash
git clone https://github.com/N64Recomp/N64Recomp.git third_party/N64Recomp
cd third_party/N64Recomp
git checkout ffb39cdad1da5de07eaaa48bd1db4a89a7986771
git submodule update --init --recursive
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target N64RecompCLI
cd ../..
```

*(Note: `build.py` automatically finds `third_party/N64Recomp/build/N64Recomp[.exe]`, or you can pass `--n64recomp /path/to/N64Recomp`.)*

---

## Step 2: Build Cruis'n USA from Your ROM

Place your legal `cruisn.z64` anywhere on disk and run:

```bash
python3 build.py --rom /path/to/cruisn.z64
```

On Windows (PowerShell or MSYS2 UCRT64):
```powershell
python build.py --rom C:\path\to\cruisn.z64
```

`build.py` will:
1. Verify your ROM SHA-256 (`86db95f3...`).
2. Package the ROM segments into a local ELF in `build/` (pure Python, no MIPS binutils required) and invoke `N64Recomp`.
3. Generate all local C translation units, overlay tables, and ROM-derived audio/synth layouts inside `build/generated/` (gitignored).
4. Compile the C++17 host runtime, Mupen64Plus RSP-HLE audio renderer, and generated units, linking `build/CruisnUSA` (Linux) or `build/CruisnUSA.exe` (Windows).

---

## Step 3: Run the Game

Copy (or symlink) your `cruisn.z64` next to the built executable (`build/cruisn.z64`) and run:

- **Linux:** `./build/CruisnUSA`
- **Windows:** `build\CruisnUSA.exe` (with `C:\msys64\ucrt64\bin` on `PATH` or adjacent SDL2/MinGW runtime DLLs)

Saves (Controller Pak `.mpk` and cartridge EEPROM `.eep`) are stored locally in `stage99v/` next to the executable.

---

## Controls & In-Game Settings Menu

- **Open Settings Menu:** `F1` or `Esc` (Gamepad: `Back + Start`)
- **Toggle Fullscreen:** `Alt + Enter` or `F11`
- **Steering:** Arrow keys / `A` & `D` / Left Stick
- **Gas / Brake:** `Z` / `X` / `A` & `B` / Triggers (standard SDL2 GameController supported)
- **Start:** `Enter` / `Start`
- **Camera / Radio / View:** `C` / `V` / `M` / `Tab` / Shoulder buttons

### Graphics & QoL Features (`cruisn_settings.ini`)
All display, frame rate, and Arcade HD visual enhancements can be configured live in the `Esc`/`F1` Settings Menu (which cleanly pauses gameplay and audio while open) and are saved automatically to `cruisn_settings.ini`:
- **Hardware OpenGL 3.3 Renderer:** Renders at `1x` (240p) through `4x` (960p) or **Native Window Resolution (1080p/1440p/4K)** on your GPU with zero frame-rate drops.
- **Frame Rate Modes:** Choose between **Smooth 60 FPS** (GPU 3D transform interpolation for buttery-smooth 60Hz motion at authentic N64 gameplay speed with untouched audio) or **Original N64 (30 FPS)** (rock-solid steady N64 cadence).
- **Display & Aspect Ratio:** Fullscreen/Windowed (`Alt+Enter`/`F11`), edge-to-edge **16:9 Widescreen** (expanded 3D horizontal FOV, full-width skies/menus with no side black bars, and unstretched HUD), or **4:3 Original** (exact pillarbox).
- **Arcade Texture & Visual Overhaul:** 4-tap N64-accurate bilinear texture filtering with distance anti-shimmer supersampling, procedural **2x Arcade HD** edge-aware texture upscaling with detail sharpening, vibrant **Arcade Vivid** color grading, and reduced **Arcade Light** distance fog.
- **Custom HD Texture Packs (Modder Tool):** Leave `Dump Textures` **OFF** during normal play. Enable it temporarily only if you want to export original textures as 32-bit BMPs into `textures_dump/<hash>_<w>x<h>.bmp` to repaint or AI-upscale them, then place your HD replacements at `textures/<hash>.bmp` next to the executable.
- **One-Click Presets:** Switch anytime between **Arcade HD 60FPS** and **Classic N64** presets.

---

## Roadmap

- **v0.1.0 Alpha:** Clean user-ROM Windows & Linux playable baseline (full races, original music/SFX, career saves & unlocks, Controller Pak & EEPROM persistence).
- **v0.2.0 QoL & Arcade Visual Overhaul (in progress):**
  - Fullscreen aspect ratio preservation & true 16:9 widescreen
  - `1x`–`4x` internal resolution scaling & persistent `F1`/`Esc` Settings Menu
  - 32-bit RGBA8888 pipeline, bilinear filtering, procedural 2x Arcade HD texture upscaling, Arcade Vivid color/fog tuning, and custom HD BMP texture pack loading & dumping

---

## License

- Host runtime and Mupen64Plus RSP-HLE components: **GPL-2.0-or-later** ([LICENSE](LICENSE)).
- See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for all third-party licenses and pinned revisions.
