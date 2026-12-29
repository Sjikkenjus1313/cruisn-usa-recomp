# Third-Party Notices and Source Pins

This project builds a native Windows and Linux executable locally from a user-supplied, legally obtained Cruis'n USA (Nintendo 64, USA Rev 2 / v1.2) cartridge image. No Nintendo or Midway copyrighted game code, ROM images, or game assets are included in this repository.

## Project License

- **Host runtime (`src/`)**: Licensed under the **GNU General Public License v2.0 or later (GPL-2.0-or-later)**. See [`LICENSE`](LICENSE).
- **Standalone build and preparation tools (`build.py`, `tools/`)**: Independently authored project tooling under MIT / GPL-2.0-or-later as noted in individual file SPDX headers.

## Bundled Third-Party Source

### Mupen64Plus RSP-HLE
- **Location**: `third_party/mupen64plus-rsp-hle/`
- **Upstream**: https://github.com/mupen64plus/mupen64plus-rsp-hle
- **Pinned Commit**: `b6881507aeb419751bbc923366d06f08b6b398ae` (unmodified)
- **License**: GPL-2.0-or-later (see `third_party/mupen64plus-rsp-hle/LICENSES`)

## External Build & Runtime Dependencies (Supplied/Built Locally by User)

### N64Recomp (Static Recompiler CLI)
- **Upstream**: https://github.com/N64Recomp/N64Recomp
- **Pinned Commit**: `ffb39cdad1da5de07eaaa48bd1db4a89a7986771`
- **License**: MIT (`third_party/n64recomp/notices/N64Recomp`)
- **Runtime Header Patch**: `third_party/n64recomp/n64recomp-runtime-header.patch` (applied locally to `include/recomp.h` during build)
- **Submodules & Licenses** (notices in `third_party/n64recomp/notices/`):
  - `rabbitizer` — MIT
  - `ELFIO` — MIT
  - `fmt` — MIT (with optional exception)
  - `tomlplusplus` — MIT
  - `sljit` — BSD-2-Clause

### SDL2
- **Upstream**: https://github.com/libsdl-org/SDL
- **License**: zlib License
- Linked dynamically against the system/MSYS2 SDL2 installation.

### DejaVu Sans Bold (Embedded 4K SDF Font Atlas)
- **Location**: `src/host/ui_font_sdf.hpp` (derived Signed Distance Field glyph atlas)
- **Upstream**: https://dejavu-fonts.github.io/
- **License**: Bitstream Vera Fonts / Arev Fonts permissive license (free to use, modify, and redistribute with copyright notice).

### Toolchain Runtime Libraries
- On Linux, links against system `libstdc++`, `libgcc`, `pthread`, `dl`, and `SDL2`.
- On Windows (MSYS2 UCRT64), links against MSYS2 UCRT64 `SDL2` and GCC runtime libraries (`libgcc_s_seh-1`, `libstdc++-6`, `libwinpthread-1`, `libiconv-2`). No MinGW/SDL2 DLLs are distributed in this source repository.
