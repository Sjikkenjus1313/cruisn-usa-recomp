# Cruis'n USA Recomp (v1.0.1)

An unofficial native PC static recompilation of **Cruis'n USA** (Nintendo 64, USA Rev 2 / v1.2) for **Windows (x64)** and **Linux (x64)** — built with [N64Recomp](https://github.com/N64Recomp/N64Recomp), OpenGL 3.3, SDL2, and Mupen64Plus RSP-HLE audio.

> ### Community Testing & Feedback Welcome!
> **v1.0.0** is our first plug-and-play public release! We would love your feedback — **bug reports, controller compatibility notes, 4K/widescreen impressions, and feature ideas** are all warmly welcome on [GitHub Issues](https://github.com/Sjikkenjus1313/cruisn-usa-recomp/issues).

> ### What's Next: Cruis'n World, Cruis'n Exotica & The Unified Cruis'n Trilogy!
> With **Cruis'n USA** now playable end-to-end, we are getting started on native PC static recompilations for **Cruis'n World** and **Cruis'n Exotica** as well! Our **long-term goal** is to bring all three games (**Cruis'n USA**, **Cruis'n World**, and **Cruis'n Exotica**) together into **one unified Cruis'n Trilogy package**.

> ### Legal Notice — Own Legal ROM Required
> This repository and its GitHub Releases contain **no copyrighted ROM images, textures, audio, or game assets**. You must supply your own legally obtained **Cruis'n USA (USA) (Rev 2 / v1.2)** cartridge dump to play.

---

## Quick Start (Plug & Play — No Compiling Required!)

1. Download the portable archive for your OS from [GitHub Releases](https://github.com/Sjikkenjus1313/cruisn-usa-recomp/releases/latest):
   - **Windows (x64):** `cruisn-usa-recomp-v1.0.1-windows-x64.zip`
   - **Linux (x64):** `cruisn-usa-recomp-v1.0.1-linux-x64.tar.gz`
2. Extract the archive anywhere on your PC.
3. Copy your own **legally obtained** **Cruis'n USA (USA) (Rev 2 / v1.2)** ROM into the **`rom/`** folder inside the extracted directory:
   - Supports **`.z64`**, **`.v64`**, and **`.n64`** automatically (any filename — byte order is detected automatically!).
   - **Expected Size:** `8,388,608` bytes (8 MiB)
   - **Expected Big-Endian `.z64` SHA-256:** `86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6`
4. Launch the game:
   - **Windows:** Double-click **`CruisnUSA.exe`**
   - **Linux:** Run **`./CruisnUSA`** *(requires `libsdl2-2.0-0` and OpenGL 3.3)*

Saves (Controller Pak `.mpk` and cartridge EEPROM `.eep`) are stored automatically in `stage99v/` next to the executable, and your display/QoL settings are saved to `cruisn_settings.ini`.

---

## Highlights (v1.0.0)

- **Native OpenGL 3.3 Renderer (Up to 4K UHD & HiDPI):**
  - Renders natively at **240p**, **480p**, **720p (HD)**, **1080p (Full HD)**, **1440p (2K QHD)**, **2160p (4K UHD)**, or **Native (Auto)** with Windows Per-Monitor v2 HiDPI support and toggleable **Hardware 4× MSAA**.
- **Smooth 60 FPS Mode & Authentic 30 FPS Mode:**
  - **Smooth 60 FPS** uses GPU 3D transform interpolation for buttery-smooth 60 Hz+ racing at exact authentic N64 gameplay speed and audio (with flicker-free trees, roadblock signs, and checkpoint flags).
  - Switch anytime to **Original N64 (30 FPS)** if you prefer classic console cadence.
- **True 16:9 Widescreen & 4:3 Original:**
  - Edge-to-edge **16:9 Widescreen** with expanded horizontal 3D FOV, seamless full-width skies/menus, and properly proportioned HUD — or exact **4:3 Original** pillarbox.
- **Arcade HD Texture Upscaling & Visual Polish:**
  - Choose between **HD Smooth (4×)** directional super-resolution, **HD Crisp (2×)**, or **Original N64 (1×)** — with razor-sharp Track Select & UI menus and zero sky-tile striping.
  - Tune **Arcade Vivid / Balanced / Original N64** color grading and **Arcade Light / Original N64 / Off** distance fog with smooth horizon fade-in.
  - Supports **Custom HD Texture Packs** (`textures/<hash>.bmp`) and an optional texture dumper for modders.
- **Save-Safe `UNLOCKABLES` Sub-Menu (`Esc / F1 → UNLOCKABLES`):**
  - Independently toggle (`YES` / `NO`) without ever modifying your career EEPROM or Controller Pak save:
    - **All Tracks (14):** Unlocks all 14 tracks on Track Select (including every career-locked track + `TAB`/`LB` switch for **Golden Gate Park**, **San Francisco**, **Indiana**, and **Washington D.C.**).
    - **Faster Cars (LV 1–4):** Unlocks all 4 paint jobs & speed upgrade tiers via **UP / DOWN** on Car Select.
    - **Secret Vehicles:** Enables **TAB / Shift / LB / RB** on Car Select to drive the **All Terrain Vehicle (Buggy)**, **School Bus**, and **Police Car** — with their official names, spec sheets, and all 4 paint/speed upgrades!
- **Full Gamepad & USB Joystick Support:**
  - Plug-and-play hot-plug support for **Xbox / XInput**, **PlayStation**, **Switch Pro**, **8BitDo**, and **generic USB Joysticks / Arcade Fightsticks** (analog stick, D-pad/hat, triggers, and buttons).
- **Authentic Audio & Full Career Persistence:**
  - Full original music, announcer, engine, and SFX via Mupen64Plus RSP-HLE, plus full Controller Pak & EEPROM career saving.

---

## Controls & In-Game Settings Menu

| Keyboard | Controller | Action |
|---|---|---|
| `Esc` or `F1` | `Back + Start` | Open / Close **Settings & Unlockables Menu** (pauses game & audio) |
| `Alt + Enter` or `F11` | — | Toggle **Fullscreen** |
| `Left` / `Right` or `A` / `D` | Left Stick / D-Pad | Steer / Navigate Menus |
| `Up` / `W` / `Space` / `X` | `RT` / `A` | Accelerate (in race) / Confirm & Upgrades (in menus) |
| `Down` / `S` / `Z` | `LT` / `B` | Brake (in race) / Back & Upgrades (in menus) |
| `Enter` | `Start` | Start / Pause |
| `C` / `V` | `Y` | Camera View |
| `M` / `Tab` (in race) | `X` | Radio / Music |
| `E` / `Q` | `RB` / `LB` (in race) | Shift Gear Up / Down (Manual) |
| `Tab` / `Shift` (in menus) | `LB` / `RB` (in menus) | Toggle **Secret Vehicles** (Car Select) / **Secret Tracks** (Track Select) when enabled in Unlockables |

---

## Roadmap — Toward the Cruis'n Trilogy Package

- **Cruis'n USA `v1.0.x` (Released):** Plug-and-play Windows & Linux portable release, OpenGL 3.3 up to 4K UHD + 4× MSAA, Smooth 60 FPS, 16:9 Widescreen, 4× HD texture upscaling, dedicated save-safe Unlockables menu, gamepad & USB joystick support, full authentic audio & career saves.
- **Cruis'n USA `v1.1.0` (Planned):** **Playable Traffic / Opponent Vehicles** — unlock all 9 in-game traffic models (trucks, vans, sedans, coupes & color variants) as drivable vehicles, expanding the playable roster from 7 to **16 vehicles**, alongside community feedback fixes on [GitHub Issues](https://github.com/Sjikkenjus1313/cruisn-usa-recomp/issues).
- **Cruis'n World (In Progress):** Native PC static recompilation bringing the same 60 FPS, 4K, Widescreen, and QoL treatment to Cruis'n World.
- **Cruis'n Exotica (Planned):** Native PC static recompilation for Cruis'n Exotica.
- **Long-Term Goal — Unified Cruis'n Trilogy Package:** All three games (**Cruis'n USA**, **Cruis'n World**, and **Cruis'n Exotica**) unified in a single launcher & package where you drop your legal ROMs into `rom/` and play any game seamlessly!

---

## Building from Source (Developers)

The git source tree contains **zero ROM bytes, zero generated game C files, and zero binaries** (verified by `python3 tools/verify_clean_repo.py`).

### Requirements
- **Python 3.11+**, **C/C++17 compiler** (`g++` / `gcc`), and **SDL2** development headers
- **N64Recomp** built from upstream commit `ffb39cdad1da5de07eaaa48bd1db4a89a7986771`

**Linux (Ubuntu / Debian):**
```bash
sudo apt update
sudo apt install build-essential cmake ninja-build git python3 libsdl2-dev
```

**Windows (MSYS2 UCRT64):**
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
                   mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2 \
                   git python
```

### Step 1: Build N64Recomp (one-time)
```bash
git clone https://github.com/N64Recomp/N64Recomp.git third_party/N64Recomp
cd third_party/N64Recomp
git checkout ffb39cdad1da5de07eaaa48bd1db4a89a7986771
git submodule update --init --recursive
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target N64RecompCLI
cd ../..
```

### Step 2: Build Cruis'n USA from Your ROM
```bash
python3 build.py --rom /path/to/cruisn.z64
```
Place your ROM into `build/rom/` (or beside `build/CruisnUSA`) and run `./build/CruisnUSA` (Linux) or `build\CruisnUSA.exe` (Windows).

---

## License

- Host runtime and Mupen64Plus RSP-HLE components: **GPL-2.0-or-later** ([LICENSE](LICENSE)).
- See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for all third-party licenses and pinned revisions.
