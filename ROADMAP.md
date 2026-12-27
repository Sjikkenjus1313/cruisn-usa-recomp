# Cruis'n USA Recomp Roadmap

## v0.1.0 Alpha (Released)

Playable native **Windows (x64)** and **Linux (x64)** static recompilation built locally from each user's legally obtained Cruis'n USA (USA Rev 2 / v1.2) `.z64` ROM.

- Single cross-platform `build.py` user-ROM build pipeline (pure-Python MIPS ELF32 builder, no `mips-linux-gnu-binutils` required)
- Full races, menus, original music & SFX via Mupen64Plus RSP-HLE audio, keyboard & SDL2 gamepad support, camera/radio/display toggles, career progression, Top 10 entry, and Controller Pak / EEPROM save persistence
- Verified on Windows (MSYS2 UCRT64) and Linux (Ubuntu)

## v0.2.0 — QoL & Arcade Visual Overhaul (In Progress)

- **Display & Aspect Ratio:** Fullscreen with proper 4:3 aspect-ratio preservation (no stretching), true 16:9 widescreen projection (expanded horizontal FOV), and integer/linear scaling
- **Internal Resolution Scaling:** 1x (320x240) / 2x (640x480) / 3x (960x720) / 4x (1280x960) and widescreen HD internal rasterization with hardware-accelerated SDL2 presentation
- **In-Game Settings Menu:** Toggleable overlay menu (F1 / Tab / Pause menu) with persistent `cruisn_settings.ini` configuration
- **Arcade-Style Graphics & Texture Enhancements:**
  - True 32-bit RGBA8888 high-color framebuffer pipeline (eliminating 16-bit RGBA5551 banding)
  - Smooth bilinear texture filtering and optional procedural detail/sharpening & arcade color vibrancy
  - External HD texture pack support (dump & override textures by content hash from `textures/`)
- **Input & Platform Polish:** Configurable controller deadzone/mapping and additional platform ports
