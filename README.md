# Cruis'n USA Recomp (v1.1.1)

An unofficial native PC static recompilation of **Cruis'n USA** (Nintendo 64, USA Rev 2 / v1.2) for **Windows (x64)** and **Linux (x64)** — built with [N64Recomp](https://github.com/N64Recomp/N64Recomp), OpenGL 3.3 Core, SDL2, and Mupen64Plus RSP-HLE audio.

> ### Community Testing & Feedback Welcome!
> Bug reports, controller compatibility notes, 4K/widescreen impressions, and feature ideas are all warmly welcome on [GitHub Issues](https://github.com/Sjikkenjus1313/cruisn-usa-recomp/issues).

> ### Part of the Cruis'n Trilogy Roadmap
> Alongside [**Cruis'n World Recomp**](https://github.com/Sjikkenjus1313/cruisn-world-recomp) (now released at `v1.0.0`!), **Cruis'n USA Recomp `v1.1.0`** brings the new 3D metallic Americana Sunset 4K menu, live 13-track SSEQ Music Player, and illustrated About the Game encyclopedia — with **Cruis'n Exotica** planned next toward **one unified Cruis'n Trilogy package**.

> ### Legal Notice — Own Legal ROM Required
> This repository and its GitHub Releases contain **no copyrighted ROM images, textures, audio, or game assets**. You must supply your own legally obtained **Cruis'n USA (USA) (Rev 2 / v1.2)** cartridge dump to play.

---

## Quick Start (Plug & Play — No Compiling Required!)

1. Download the portable archive for your OS from [GitHub Releases](https://github.com/Sjikkenjus1313/cruisn-usa-recomp/releases/latest):
   - **Windows (x64):** `cruisn-usa-recomp-v1.1.1-windows-x64.zip`
   - **Linux (x64):** `cruisn-usa-recomp-v1.1.1-linux-x64.tar.gz`
2. Extract the archive anywhere on your PC.
3. Copy your own **legally obtained** **Cruis'n USA (USA) (Rev 2 / v1.2)** ROM into the **`rom/`** folder inside the extracted directory:
   - Supports **`.z64`**, **`.v64`**, and **`.n64`** automatically (any filename — byte order is detected automatically!).
   - **Expected Size:** `8,388,608` bytes (8 MiB)
   - **Expected Big-Endian `.z64` SHA-256:** `86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6`
4. Launch the game:
   - **Windows:** Double-click **`CruisnUSA.exe`** (starts in **Fullscreen** by default; press `F11` or `Alt+Enter` anytime to toggle windowed mode)
   - **Linux:** Run **`./CruisnUSA`** *(requires `libsdl2-2.0-0` and OpenGL 3.3)*

Saves (Controller Pak `.mpk` and cartridge EEPROM `.eep`) are stored automatically in `stage99v/` next to the executable, and your display/QoL settings are saved to `cruisn_settings.ini`.

---

## Highlights (v1.1.1)

- **3D Metallic Americana Sunset & Chrome Menu with 4K SDF Fonts (`Esc` / `F1`):**
  - Custom Cruis'n USA-themed cherry-red, brushed bumper-chrome, California sunset gold, and Route 66 turquoise 3D UI rendered with GPU **Signed Distance Field (SDF) fonts** that stay razor-sharp all the way to **4K UHD**.
  - Launches in borderless **Fullscreen** by default (`F11` / `Alt+Enter` to toggle), with a custom multi-resolution Cruis'n USA icon embedded in `CruisnUSA.exe` and the window titlebar/taskbar.
- **Playable Album 13-Track Music Player / Jukebox (`Esc / F1 → MUSIC PLAYER`):**
  - Play all **13 official N64 soundtrack & radio tracks** (*Cruis'n USA Theme*, *Surfari Monster*, *Redline Shuffle*, *House Special*, *Deadwood Ride*, *Tubular Surf*, *Roadkill Jam*, *Bluegrass Boogie*, *Checkpoint Finish*, *Continue / Buy-In*, *Trophy Fanfare*, *White House Ending*, *Time Up / Game Over*) continuously as a **Playable Album** with automatic track-to-track progression (`ALBUM: AUTO-NEXT` or `REPEAT 1` via `M`/`R` or Gamepad `Y`, `P` to play album from Track #01), live track progress bar, "Up Next" preview, and an animated **24-band metallic equalizer** — seamlessly resuming your race music on exit.
- **Illustrated `ABOUT THE GAME` Encyclopedia (`Esc / F1 → ABOUT GAME`):**
  - 4 illustrated tabs with framed showcase artwork and auto-captured live gameplay screenshots covering **Overview & Coast-to-Coast Tour**, **Soundtrack & Radio**, **1994 Arcade vs. 1996 N64 vs. Recomp v1.1.0 Differences**, and **Driving Instructions & Controls**.
- **Native OpenGL 3.3 Core Renderer (Up to 4K UHD & HiDPI):**
  - Renders natively at **240p**, **480p**, **720p (HD)**, **1080p (Full HD)**, **1440p (2K QHD)**, **2160p (4K UHD)**, or **Native (Auto 4K)** with Windows Per-Monitor v2 HiDPI support and toggleable **Hardware 4× MSAA**.
- **Smooth 60 FPS Mode & Authentic 30 FPS Mode:**
  - **Smooth 60 FPS** uses GPU 3D transform interpolation for buttery-smooth 60 Hz+ racing at exact authentic N64 gameplay speed and audio (with flicker-free trees, roadblock signs, and checkpoint flags), or switch anytime to **Original N64 (30 FPS)**.
- **True 16:9 Widescreen & 4:3 Original:**
  - Edge-to-edge **16:9 Widescreen** with expanded horizontal 3D FOV, seamless full-width skies/menus, and properly proportioned HUD — or exact **4:3 Original** pillarbox.
- **Arcade HD Texture Upscaling & Visual Polish:**
  - Choose between **HD Smooth (4×)** directional super-resolution, **HD Crisp (2×)**, or **Original N64 (1×)**, plus **Arcade Vivid / Balanced / Original N64** color grading, **Arcade Light / Original N64 / Off** distance fog, custom HD texture packs (`textures/`), and an optional texture dumper.
- **Save-Safe `UNLOCKABLES` Sub-Menu (`Esc / F1 → UNLOCKABLES`):**
  - Independently toggle without ever modifying your career EEPROM or Controller Pak save:
    - **All 14 USA Tracks + Secret Courses:** Unlocks all 14 tracks on Track Select (`TAB`/`LB` toggles **Golden Gate Park**, **San Francisco**, **Indiana**, and **Washington D.C.**).
    - **Faster Cars & Custom Paint (LV 1–4):** Unlocks all 4 paint jobs & speed upgrade tiers via **UP / DOWN** on Car Select.
    - **Secret Vehicles (ATV / Bus / Police):** Enables **TAB / Shift / LB / RB** on Car Select to drive the **All Terrain Vehicle (Buggy)**, **School Bus**, and **Police Car** — with official nameplates, specs, and all 4 paint/speed upgrades!
- **Full Gamepad & USB Joystick Support:**
  - Plug-and-play hot-plug support for **Xbox / XInput**, **PlayStation**, **Switch Pro**, **8BitDo**, and **generic USB Joysticks / Arcade Fightsticks**.
- **Authentic Audio & Full Career Persistence:**
  - Full original music, announcer, engine, and SFX via Mupen64Plus RSP-HLE, plus full Controller Pak & EEPROM career saving.

---

## Controls & In-Game Menu

| Keyboard | Controller | Action |
|---|---|---|
| `Esc` or `F1` | `Back + Start` | Open / Close **3D Menu** (Settings, Unlockables, Music Player, About) |
| `Tab` / `PgUp` / `PgDn` | `LB` / `RB` *(in menu)* | Jump between **Settings / Unlockables / Music Player / About** |
| `Alt + Enter` or `F11` | — | Toggle **Fullscreen / Windowed** |
| `F12` | — | Save Screenshot (`.bmp`) |
| `Left` / `Right` or `A` / `D` | Left Stick / D-Pad | Steer / Navigate Menus |
| `Up` / `W` / `Space` / `X` | `RT` / `A` | Accelerate (double-tap for wheelie!) / Confirm & Upgrades (in menus) |
| `Down` / `S` / `Z` | `LT` / `B` | Brake (in race) / Back & Upgrades (in menus) |
| `Enter` | `Start` | Start / Pause |
| `C` / `V` | `Y` | Camera View |
| `M` / `Tab` (in race) | `X` | Radio / Music (cycle all 7 radio stations!) |
| `E` / `Q` | `RB` / `LB` (in race) | Shift Gear Up / Down (Manual) |
| `Tab` / `Shift` (in menus) | `LB` / `RB` (in menus) | Toggle **Secret Vehicles** (Car Select) / **Secret Tracks** (Track Select) when enabled |

---

## Building from Source (Developers)

The git source tree contains **zero ROM bytes, zero generated game C files, and zero binaries** (verified by `python3 tools/verify_clean_repo.py`).

### Requirements
- **Python 3.11+**, **C/C++17 compiler** (`g++` / `gcc`), and **SDL2** development headers
- **N64Recomp** built from upstream commit `ffb39cdad1da5de07eaaa48bd1db4a89a7986771`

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
- See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for all third-party licenses and pinned revisions (including DejaVu Sans Bold SDF font attribution).
