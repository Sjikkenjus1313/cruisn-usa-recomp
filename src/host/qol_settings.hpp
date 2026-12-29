// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <string>

namespace qol {

enum AspectMode : int {
    ASPECT_16_9 = 0,
    ASPECT_4_3 = 1,
};

enum FpsMode : int {
    FPS_SMOOTH_60 = 0,    // 60 FPS GPU-interpolated motion, authentic N64 30Hz gameplay speed & audio
    FPS_ORIGINAL_30 = 1,  // Rock-solid steady original N64 30 FPS
};

enum TexFilterMode : int {
    FILTER_BILINEAR = 0,
    FILTER_NEAREST = 1,
};

enum TexDetailMode : int {
    DETAIL_ARCADE_HD = 0,  // True 4x directional super-resolution + 5-bit de-banding + photo clarity
    DETAIL_CRISP = 1,      // Clean 2x crisp upscaling
    DETAIL_ORIGINAL = 2,   // Authentic 1x N64 texels
};

enum ColorMode : int {
    COLOR_ARCADE_VIVID = 0,
    COLOR_BALANCED = 1,
    COLOR_ORIGINAL_N64 = 2,
};

enum FogMode : int {
    FOG_ARCADE_LIGHT = 0,
    FOG_ORIGINAL_N64 = 1,
    FOG_OFF = 2,
};

struct Settings {
    bool fullscreen = false;
    int aspect_mode = ASPECT_16_9;
    // 1=240p, 2=480p, 3=720p, 4=1080p, 5=Native (Auto up to 4K), 6=1440p (2K), 7=2160p (4K UHD)
    int res_scale = 5;
    bool msaa_4x = true;
    int fps_mode = FPS_SMOOTH_60;
    int tex_filter = FILTER_BILINEAR;
    int tex_detail = DETAIL_ARCADE_HD;
    int color_mode = COLOR_ARCADE_VIVID;
    int fog_mode = FOG_ARCADE_LIGHT;
    bool linear_present = true;
    bool show_fps = false;
    bool dump_textures = false;
    bool hd_textures = true;
    bool unlock_tracks = false;       // All 14 tracks selectable & playable
    bool unlock_upgrades = false;     // All 4 car upgrade levels & paint colors (LV 1-4)
    bool unlock_secret_cars = false;  // Secret vehicles: ATV (Buggy), School Bus, Police Car

    void apply_arcade_preset() {
        aspect_mode = ASPECT_16_9;
        res_scale = 5;
        msaa_4x = true;
        fps_mode = FPS_SMOOTH_60;
        tex_filter = FILTER_BILINEAR;
        tex_detail = DETAIL_ARCADE_HD;
        color_mode = COLOR_ARCADE_VIVID;
        fog_mode = FOG_ARCADE_LIGHT;
        linear_present = true;
        hd_textures = true;
    }

    void apply_classic_preset() {
        aspect_mode = ASPECT_4_3;
        res_scale = 1;
        msaa_4x = false;
        fps_mode = FPS_ORIGINAL_30;
        tex_filter = FILTER_NEAREST;
        tex_detail = DETAIL_ORIGINAL;
        color_mode = COLOR_ORIGINAL_N64;
        fog_mode = FOG_ORIGINAL_N64;
        linear_present = false;
        hd_textures = false;
    }

    void resolve_render_size(int win_w, int win_h, int& out_w, int& out_h) const {
        const bool wide = (aspect_mode == ASPECT_16_9);
        if (res_scale == 5) {
            int rw = std::max(320, win_w);
            int rh = std::max(240, win_h);
            float target = target_aspect();
            float cur = static_cast<float>(rw) / static_cast<float>(rh);
            if (cur > target) rw = std::max(320, static_cast<int>(rh * target + 0.5f));
            else rh = std::max(240, static_cast<int>(rw / target + 0.5f));
            out_w = std::clamp(rw, 320, 3840);
            out_h = std::clamp(rh, 240, 2160);
            return;
        }
        switch (res_scale) {
            case 1: out_h = 240;  out_w = wide ? 426  : 320;  return;
            case 2: out_h = 480;  out_w = wide ? 854  : 640;  return;
            case 3: out_h = 720;  out_w = wide ? 1280 : 960;  return;
            case 4: out_h = 1080; out_w = wide ? 1920 : 1440; return;
            case 6: out_h = 1440; out_w = wide ? 2560 : 1920; return;
            case 7: out_h = 2160; out_w = wide ? 3840 : 2880; return;
            default: out_h = 720; out_w = wide ? 1280 : 960;  return;
        }
    }

    float target_aspect() const {
        if (aspect_mode == ASPECT_16_9) return 16.0f / 9.0f;
        return 4.0f / 3.0f;
    }
};

inline Settings g_settings{};
inline std::atomic<uint32_t> g_settings_gen{1};
inline std::atomic<bool> g_menu_open{false};
inline std::atomic<bool> g_quit_requested{false};

inline const char* kConfigFile = "cruisn_settings.ini";

inline void save_settings(const Settings& s) {
    std::ofstream f(kConfigFile, std::ios::trunc);
    if (!f) return;
    f << "# Cruis'n USA Recomp Settings\n";
    f << "fullscreen=" << (s.fullscreen ? 1 : 0) << "\n";
    f << "aspect_mode=" << s.aspect_mode << "\n";
    f << "res_scale=" << s.res_scale << "\n";
    f << "msaa_4x=" << (s.msaa_4x ? 1 : 0) << "\n";
    f << "fps_mode=" << s.fps_mode << "\n";
    f << "tex_filter=" << s.tex_filter << "\n";
    f << "tex_detail=" << s.tex_detail << "\n";
    f << "color_mode=" << s.color_mode << "\n";
    f << "fog_mode=" << s.fog_mode << "\n";
    f << "linear_present=" << (s.linear_present ? 1 : 0) << "\n";
    f << "show_fps=" << (s.show_fps ? 1 : 0) << "\n";
    f << "dump_textures=" << (s.dump_textures ? 1 : 0) << "\n";
    f << "hd_textures=" << (s.hd_textures ? 1 : 0) << "\n";
    f << "unlock_tracks=" << (s.unlock_tracks ? 1 : 0) << "\n";
    f << "unlock_upgrades=" << (s.unlock_upgrades ? 1 : 0) << "\n";
    f << "unlock_secret_cars=" << (s.unlock_secret_cars ? 1 : 0) << "\n";
}

inline void load_settings(Settings& s) {
    std::ifstream f(kConfigFile);
    if (!f) return;
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        int v = std::atoi(line.substr(eq + 1).c_str());
        if (k == "fullscreen") s.fullscreen = (v != 0);
        else if (k == "aspect_mode") s.aspect_mode = (v == 1) ? ASPECT_4_3 : ASPECT_16_9;
        else if (k == "res_scale") s.res_scale = std::clamp(v, 1, 7);
        else if (k == "msaa_4x") s.msaa_4x = (v != 0);
        else if (k == "fps_mode") s.fps_mode = std::clamp(v, 0, 1);
        else if (k == "tex_filter") s.tex_filter = std::clamp(v, 0, 1);
        else if (k == "tex_detail") s.tex_detail = std::clamp(v, 0, 2);
        else if (k == "color_mode") s.color_mode = std::clamp(v, 0, 2);
        else if (k == "fog_mode") s.fog_mode = std::clamp(v, 0, 2);
        else if (k == "linear_present") s.linear_present = (v != 0);
        else if (k == "show_fps") s.show_fps = (v != 0);
        else if (k == "dump_textures") s.dump_textures = (v != 0);
        else if (k == "hd_textures") s.hd_textures = (v != 0);
        else if (k == "unlock_tracks") s.unlock_tracks = (v != 0);
        else if (k == "unlock_upgrades") s.unlock_upgrades = (v != 0);
        else if (k == "unlock_secret_cars") s.unlock_secret_cars = (v != 0);
        else if (k == "unlock_secrets") {
            s.unlock_tracks = (v == 1 || v == 3);
            s.unlock_upgrades = (v == 1 || v == 2);
            s.unlock_secret_cars = (v == 1 || v == 2);
        }
    }
    g_settings_gen.fetch_add(1, std::memory_order_release);
}

inline SDL_Rect compute_present_rect(int win_w, int win_h, const Settings& s) {
    if (win_w <= 0 || win_h <= 0) return SDL_Rect{0, 0, 640, 480};
    const float target = s.target_aspect();
    const float win_aspect = static_cast<float>(win_w) / static_cast<float>(win_h);
    int dst_w = win_w;
    int dst_h = win_h;
    if (win_aspect > target) {
        dst_h = win_h;
        dst_w = static_cast<int>(win_h * target + 0.5f);
    } else {
        dst_w = win_w;
        dst_h = static_cast<int>(win_w / target + 0.5f);
    }
    dst_w = std::clamp(dst_w, 1, win_w);
    dst_h = std::clamp(dst_h, 1, win_h);
    return SDL_Rect{(win_w - dst_w) / 2, (win_h - dst_h) / 2, dst_w, dst_h};
}

// Minimal 5x7 uppercase/ASCII bitmap font for crisp zero-dependency overlay UI.
inline const uint8_t* glyph_5x7(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    static constexpr uint8_t kBlank[7] = {0,0,0,0,0,0,0};
    switch (c) {
        case 'A': { static constexpr uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'B': { static constexpr uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g; }
        case 'C': { static constexpr uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g; }
        case 'D': { static constexpr uint8_t g[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}; return g; }
        case 'E': { static constexpr uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g; }
        case 'F': { static constexpr uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g; }
        case 'G': { static constexpr uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; return g; }
        case 'H': { static constexpr uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'I': { static constexpr uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case 'J': { static constexpr uint8_t g[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g; }
        case 'K': { static constexpr uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g; }
        case 'L': { static constexpr uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g; }
        case 'M': { static constexpr uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g; }
        case 'N': { static constexpr uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g; }
        case 'O': { static constexpr uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'P': { static constexpr uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g; }
        case 'Q': { static constexpr uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g; }
        case 'R': { static constexpr uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g; }
        case 'S': { static constexpr uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g; }
        case 'T': { static constexpr uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        case 'U': { static constexpr uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'V': { static constexpr uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g; }
        case 'W': { static constexpr uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g; }
        case 'X': { static constexpr uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g; }
        case 'Y': { static constexpr uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g; }
        case 'Z': { static constexpr uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g; }
        case '0': { static constexpr uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g; }
        case '1': { static constexpr uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case '2': { static constexpr uint8_t g[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; return g; }
        case '3': { static constexpr uint8_t g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g; }
        case '4': { static constexpr uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g; }
        case '5': { static constexpr uint8_t g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g; }
        case '6': { static constexpr uint8_t g[7]={0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; return g; }
        case '7': { static constexpr uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g; }
        case '8': { static constexpr uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g; }
        case '9': { static constexpr uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; return g; }
        case ':': { static constexpr uint8_t g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; return g; }
        case '-': { static constexpr uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g; }
        case '+': { static constexpr uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g; }
        case '.': { static constexpr uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; return g; }
        case '/': { static constexpr uint8_t g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; return g; }
        case '(': { static constexpr uint8_t g[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02}; return g; }
        case ')': { static constexpr uint8_t g[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08}; return g; }
        case '[': { static constexpr uint8_t g[7]={0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}; return g; }
        case ']': { static constexpr uint8_t g[7]={0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; return g; }
        case '<': { static constexpr uint8_t g[7]={0x02,0x04,0x08,0x10,0x08,0x04,0x02}; return g; }
        case '>': { static constexpr uint8_t g[7]={0x08,0x04,0x02,0x01,0x02,0x04,0x08}; return g; }
        case '\'': { static constexpr uint8_t g[7]={0x04,0x04,0x00,0x00,0x00,0x00,0x00}; return g; }
        case '|': { static constexpr uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        case '!': { static constexpr uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x00,0x04}; return g; }
        case '?': { static constexpr uint8_t g[7]={0x0E,0x11,0x01,0x06,0x04,0x00,0x04}; return g; }
        case '=': { static constexpr uint8_t g[7]={0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; return g; }
        case ',': { static constexpr uint8_t g[7]={0x00,0x00,0x00,0x00,0x04,0x04,0x08}; return g; }
        default: return kBlank;
    }
}

using RectFn = std::function<void(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t a)>;

inline void draw_text_cb(const RectFn& fill_rect, int x, int y, int scale, const char* text, SDL_Color col) {
    int cx = x;
    for (const char* p = text; *p; ++p) {
        const uint8_t* rows = glyph_5x7(*p);
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = rows[row];
            for (int col_i = 0; col_i < 5; ++col_i) {
                if (bits & (1u << (4 - col_i))) {
                    fill_rect(cx + col_i * scale, y + row * scale, scale, scale, col.r, col.g, col.b, col.a);
                }
            }
        }
        cx += 6 * scale;
    }
}

struct MenuState {
    static constexpr int kItemCount = 15;
    static constexpr int kUnlockItemCount = 4;
    int page = 0;  // 0 = Main Settings, 1 = Unlockables sub-menu
    int selected = 0;
    int unlock_selected = 0;
    uint32_t last_pad_nav_ms = 0;
    bool prev_toggle_btn = false;

    static int cycle_res_scale(int cur, int dir) {
        static constexpr int kOrder[7] = {1, 2, 3, 4, 6, 7, 5};
        int idx = 6;
        for (int i = 0; i < 7; ++i) {
            if (kOrder[i] == cur) { idx = i; break; }
        }
        idx = (idx + (dir > 0 ? 1 : 6)) % 7;
        return kOrder[idx];
    }

    static const char* res_scale_label(int v) {
        switch (v) {
            case 1: return "240P (1X N64)";
            case 2: return "480P (2X)";
            case 3: return "720P (HD)";
            case 4: return "1080P (FULL HD)";
            case 6: return "1440P (2K QHD)";
            case 7: return "2160P (4K UHD)";
            case 5: default: return "NATIVE (AUTO)";
        }
    }

    void adjust(int dir, Settings& s, SDL_Window* win) {
        if (page == 1) {
            bool changed = true;
            switch (unlock_selected) {
                case 0: s.unlock_tracks = !s.unlock_tracks; break;
                case 1: s.unlock_upgrades = !s.unlock_upgrades; break;
                case 2: s.unlock_secret_cars = !s.unlock_secret_cars; break;
                case 3:
                    changed = false;
                    if (dir == 0 || dir < 0) page = 0;
                    break;
                default: changed = false; break;
            }
            if (changed) {
                g_settings_gen.fetch_add(1, std::memory_order_release);
                save_settings(s);
            }
            return;
        }

        bool changed = true;
        switch (selected) {
            case 0:  // Display Mode
                s.fullscreen = !s.fullscreen;
                SDL_SetWindowFullscreen(win, s.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                break;
            case 1:  // Aspect Ratio (16:9 Widescreen / 4:3 Original)
                s.aspect_mode = (s.aspect_mode + 1) % 2;
                break;
            case 2:  // Internal Resolution (up to 4K UHD + Native Auto 4K)
                s.res_scale = cycle_res_scale(s.res_scale, dir);
                break;
            case 3:  // Hardware 4x MSAA Anti-Aliasing
                s.msaa_4x = !s.msaa_4x;
                break;
            case 4:  // Frame Rate
                s.fps_mode = (s.fps_mode + 1) % 2;
                break;
            case 5:  // Texture Filtering
                s.tex_filter = (s.tex_filter + 1) % 2;
                break;
            case 6:  // Texture Detail
                s.tex_detail = (s.tex_detail + (dir > 0 ? 1 : 2)) % 3;
                break;
            case 7:  // Arcade Color & Lighting
                s.color_mode = (s.color_mode + (dir > 0 ? 1 : 2)) % 3;
                break;
            case 8:  // Distance Fog
                s.fog_mode = (s.fog_mode + (dir > 0 ? 1 : 2)) % 3;
                break;
            case 9:  // Open Unlockables Sub-Menu
                changed = false;
                if (dir >= 0) {
                    page = 1;
                    unlock_selected = 0;
                }
                break;
            case 10: // HD Texture Packs
                s.hd_textures = !s.hd_textures;
                break;
            case 11: // Dump Textures
                s.dump_textures = !s.dump_textures;
                break;
            case 12: // Show FPS
                s.show_fps = !s.show_fps;
                break;
            case 13: // Preset toggle
                if (dir >= 0) s.apply_arcade_preset();
                else s.apply_classic_preset();
                break;
            case 14: // Resume
                changed = false;
                if (dir == 0) g_menu_open.store(false, std::memory_order_release);
                break;
            default:
                changed = false;
                break;
        }
        if (changed) {
            g_settings_gen.fetch_add(1, std::memory_order_release);
            save_settings(s);
        }
    }

    bool handle_key(SDL_Keycode key, SDL_Keymod mod, Settings& s, SDL_Window* win) {
        if (key == SDLK_F11 || (key == SDLK_RETURN && (mod & KMOD_ALT))) {
            s.fullscreen = !s.fullscreen;
            SDL_SetWindowFullscreen(win, s.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
            g_settings_gen.fetch_add(1, std::memory_order_release);
            save_settings(s);
            return true;
        }
        if (key == SDLK_F1 || key == SDLK_ESCAPE) {
            if (g_menu_open.load(std::memory_order_acquire) && page == 1) {
                page = 0;
                return true;
            }
            bool now_open = !g_menu_open.load(std::memory_order_acquire);
            if (now_open) page = 0;
            g_menu_open.store(now_open, std::memory_order_release);
            return true;
        }
        if (!g_menu_open.load(std::memory_order_acquire)) {
            return false;
        }
        const int count = (page == 1) ? kUnlockItemCount : kItemCount;
        int& cur = (page == 1) ? unlock_selected : selected;
        if (key == SDLK_UP || key == SDLK_w) {
            cur = (cur + count - 1) % count;
            return true;
        }
        if (key == SDLK_DOWN || key == SDLK_s) {
            cur = (cur + 1) % count;
            return true;
        }
        if (key == SDLK_LEFT || key == SDLK_a) {
            adjust(-1, s, win);
            return true;
        }
        if (key == SDLK_RIGHT || key == SDLK_d) {
            adjust(+1, s, win);
            return true;
        }
        if (key == SDLK_BACKSPACE && page == 1) {
            page = 0;
            return true;
        }
        if (key == SDLK_RETURN || key == SDLK_SPACE) {
            if (page == 1) {
                if (unlock_selected == 3) page = 0;
                else adjust(+1, s, win);
            } else if (selected == 14) {
                g_menu_open.store(false, std::memory_order_release);
            } else if (selected == 9) {
                page = 1;
                unlock_selected = 0;
            } else {
                adjust(+1, s, win);
            }
            return true;
        }
        if (key == SDLK_q) {
            g_quit_requested.store(true, std::memory_order_release);
            return true;
        }
        return true;
    }

    void poll_gamepad(SDL_GameController* ctrl, Settings& s, SDL_Window* win) {
        if (!ctrl || !SDL_GameControllerGetAttached(ctrl)) return;
        const bool back = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_BACK) != 0;
        const bool start = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_START) != 0;
        const bool toggle = back && start;
        if (toggle && !prev_toggle_btn) {
            bool now_open = !g_menu_open.load(std::memory_order_acquire);
            if (now_open) page = 0;
            g_menu_open.store(now_open, std::memory_order_release);
        }
        prev_toggle_btn = toggle;
        if (!g_menu_open.load(std::memory_order_acquire)) return;

        uint32_t now = SDL_GetTicks();
        if (now - last_pad_nav_ms < 160u) return;

        int ly = SDL_GameControllerGetAxis(ctrl, SDL_CONTROLLER_AXIS_LEFTY);
        int lx = SDL_GameControllerGetAxis(ctrl, SDL_CONTROLLER_AXIS_LEFTX);
        bool up = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_DPAD_UP) || ly < -16000;
        bool dn = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ly > 16000;
        bool lf = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || lx < -16000;
        bool rt = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || lx > 16000;
        bool btn_a = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_A) != 0;
        bool btn_b = SDL_GameControllerGetButton(ctrl, SDL_CONTROLLER_BUTTON_B) != 0;

        const int count = (page == 1) ? kUnlockItemCount : kItemCount;
        int& cur = (page == 1) ? unlock_selected : selected;
        if (up) { cur = (cur + count - 1) % count; last_pad_nav_ms = now; }
        else if (dn) { cur = (cur + 1) % count; last_pad_nav_ms = now; }
        else if (lf) { adjust(-1, s, win); last_pad_nav_ms = now; }
        else if (rt) { adjust(+1, s, win); last_pad_nav_ms = now; }
        else if (btn_a) {
            if (page == 1) adjust(unlock_selected == 3 ? 0 : +1, s, win);
            else adjust(selected == 14 ? 0 : +1, s, win);
            last_pad_nav_ms = now;
        } else if (btn_b) {
            if (page == 1) page = 0;
            else g_menu_open.store(false, std::memory_order_release);
            last_pad_nav_ms = now;
        }
    }

    void poll_joystick(SDL_Joystick* joy, Settings& s, SDL_Window* win) {
        if (!joy || !SDL_JoystickGetAttached(joy)) return;
        const int nbtns = SDL_JoystickNumButtons(joy);
        auto jbtn = [&](int idx) -> bool { return idx < nbtns && SDL_JoystickGetButton(joy, idx) != 0; };
        const bool back = jbtn(6) || jbtn(8);
        const bool start = jbtn(7) || jbtn(9);
        const bool toggle = back && start;
        if (toggle && !prev_toggle_btn) {
            bool now_open = !g_menu_open.load(std::memory_order_acquire);
            if (now_open) page = 0;
            g_menu_open.store(now_open, std::memory_order_release);
        }
        prev_toggle_btn = toggle;
        if (!g_menu_open.load(std::memory_order_acquire)) return;

        uint32_t now = SDL_GetTicks();
        if (now - last_pad_nav_ms < 160u) return;

        const int naxes = SDL_JoystickNumAxes(joy);
        const int lx = (naxes > 0) ? SDL_JoystickGetAxis(joy, 0) : 0;
        const int ly = (naxes > 1) ? SDL_JoystickGetAxis(joy, 1) : 0;
        const uint8_t hat = (SDL_JoystickNumHats(joy) > 0) ? SDL_JoystickGetHat(joy, 0) : 0;
        bool up = (hat & SDL_HAT_UP) != 0 || ly < -16000;
        bool dn = (hat & SDL_HAT_DOWN) != 0 || ly > 16000;
        bool lf = (hat & SDL_HAT_LEFT) != 0 || lx < -16000;
        bool rt = (hat & SDL_HAT_RIGHT) != 0 || lx > 16000;
        bool btn_a = jbtn(0);
        bool btn_b = jbtn(1) || jbtn(2);

        const int count = (page == 1) ? kUnlockItemCount : kItemCount;
        int& cur = (page == 1) ? unlock_selected : selected;
        if (up) { cur = (cur + count - 1) % count; last_pad_nav_ms = now; }
        else if (dn) { cur = (cur + 1) % count; last_pad_nav_ms = now; }
        else if (lf) { adjust(-1, s, win); last_pad_nav_ms = now; }
        else if (rt) { adjust(+1, s, win); last_pad_nav_ms = now; }
        else if (btn_a) {
            if (page == 1) adjust(unlock_selected == 3 ? 0 : +1, s, win);
            else adjust(selected == 14 ? 0 : +1, s, win);
            last_pad_nav_ms = now;
        } else if (btn_b) {
            if (page == 1) page = 0;
            else g_menu_open.store(false, std::memory_order_release);
            last_pad_nav_ms = now;
        }
    }

    void render_cb(const RectFn& fill_rect, int win_w, int win_h, const Settings& s) const {
        if (!g_menu_open.load(std::memory_order_acquire)) return;

        fill_rect(0, 0, win_w, win_h, 4, 8, 22, 165);

        const int scale = std::clamp(win_h / 320, 1, 6);
        const int panel_w = std::min(win_w - 24, 380 * scale);
        const int row_h = 12 * scale;
        const int b = std::max(2, scale);

        if (page == 1) {
            const int panel_h = std::min(win_h - 24, (kUnlockItemCount + 9) * row_h);
            const int px = (win_w - panel_w) / 2;
            const int py = (win_h - panel_h) / 2;

            fill_rect(px, py, panel_w, panel_h, 12, 22, 52, 238);
            fill_rect(px, py, panel_w, b, 255, 200, 40, 255);
            fill_rect(px, py + panel_h - b, panel_w, b, 255, 200, 40, 255);
            fill_rect(px, py, b, panel_h, 255, 200, 40, 255);
            fill_rect(px + panel_w - b, py, b, panel_h, 255, 200, 40, 255);

            fill_rect(px + b, py + b, panel_w - 2 * b, row_h + 4 * scale, 185, 28, 36, 255);
            draw_text_cb(fill_rect, px + 10 * scale, py + 4 * scale, scale,
                         "CRUIS'N USA UNLOCKABLES  [PAUSED]", SDL_Color{255, 235, 90, 255});

            const char* ulabels[kUnlockItemCount] = {
                "ALL TRACKS (14)",
                "FASTER CARS (LV 1-4)",
                "SECRET VEHICLES",
                "BACK TO SETTINGS",
            };
            const char* uvals[kUnlockItemCount] = {
                s.unlock_tracks ? "YES" : "NO",
                s.unlock_upgrades ? "YES (SPEED + PAINT)" : "NO",
                s.unlock_secret_cars ? "YES (ATV/BUS/POLICE)" : "NO",
                "PRESS ENTER / ESC",
            };

            const int list_y = py + row_h + 10 * scale;
            for (int i = 0; i < kUnlockItemCount; ++i) {
                const int ry = list_y + i * row_h;
                const bool sel = (i == unlock_selected);
                if (sel) {
                    fill_rect(px + 6 * scale, ry - 2 * scale, panel_w - 12 * scale, row_h - scale, 255, 195, 30, 235);
                }
                const SDL_Color lcol = sel ? SDL_Color{12, 16, 36, 255} : SDL_Color{220, 232, 255, 255};
                const SDL_Color vcol = sel ? SDL_Color{12, 16, 36, 255} : SDL_Color{255, 220, 95, 255};
                draw_text_cb(fill_rect, px + 12 * scale, ry, scale, ulabels[i], lcol);
                draw_text_cb(fill_rect, px + 168 * scale, ry, scale, uvals[i], vcol);
            }

            const int tip_y = list_y + (kUnlockItemCount + 1) * row_h;
            draw_text_cb(fill_rect, px + 12 * scale, tip_y, scale,
                         "TRACK SELECT: TAB / LB SWITCHES SECRET TRACKS",
                         SDL_Color{185, 215, 255, 255});
            draw_text_cb(fill_rect, px + 12 * scale, tip_y + row_h, scale,
                         "CAR SELECT: UP/DN=SPEED+PAINT  TAB/LB=ATV/BUS/COP",
                         SDL_Color{185, 215, 255, 255});
            draw_text_cb(fill_rect, px + 12 * scale, tip_y + 2 * row_h, scale,
                         "SAVE-SAFE: NEVER MODIFIES YOUR CAREER SAVE!",
                         SDL_Color{140, 230, 160, 255});

            const int foot_y = py + panel_h - row_h - 4 * scale;
            draw_text_cb(fill_rect, px + 10 * scale, foot_y, scale,
                         "LEFT/RIGHT/ENTER:TOGGLE   ESC/BACKSPACE:BACK",
                         SDL_Color{160, 190, 240, 255});
            return;
        }

        const int panel_h = std::min(win_h - 24, (kItemCount + 5) * row_h);
        const int px = (win_w - panel_w) / 2;
        const int py = (win_h - panel_h) / 2;

        fill_rect(px, py, panel_w, panel_h, 12, 22, 52, 238);
        // Gold border
        fill_rect(px, py, panel_w, b, 255, 200, 40, 255);
        fill_rect(px, py + panel_h - b, panel_w, b, 255, 200, 40, 255);
        fill_rect(px, py, b, panel_h, 255, 200, 40, 255);
        fill_rect(px + panel_w - b, py, b, panel_h, 255, 200, 40, 255);

        // Header bar
        fill_rect(px + b, py + b, panel_w - 2 * b, row_h + 4 * scale, 185, 28, 36, 255);
        draw_text_cb(fill_rect, px + 10 * scale, py + 4 * scale, scale,
                     "CRUIS'N USA SETTINGS  [PAUSED]", SDL_Color{255, 235, 90, 255});

        static const char* kAspects[2] = {"16:9 WIDESCREEN", "4:3 ORIGINAL"};
        static const char* kFps[2]     = {"SMOOTH 60 FPS", "ORIGINAL N64 (30)"};
        static const char* kFilters[2] = {"BILINEAR HD", "NEAREST"};
        static const char* kDetails[3] = {"HD SMOOTH (4X)", "HD CRISP (2X)", "ORIGINAL N64 (1X)"};
        static const char* kColors[3]  = {"ARCADE VIVID", "BALANCED", "ORIGINAL N64"};
        static const char* kFog[3]     = {"ARCADE LIGHT", "ORIGINAL N64", "OFF"};

        const int ucnt = (s.unlock_tracks ? 1 : 0) + (s.unlock_upgrades ? 1 : 0) + (s.unlock_secret_cars ? 1 : 0);
        const char* unlock_summary = (ucnt == 0) ? "OFF  [OPEN >]"
                                   : (ucnt == 3) ? "ALL ON  [OPEN >]"
                                                 : "CUSTOM  [OPEN >]";

        const char* labels[kItemCount] = {
            "DISPLAY MODE",
            "ASPECT RATIO",
            "RESOLUTION",
            "ANTI-ALIASING",
            "FRAME RATE",
            "TEX FILTERING",
            "TEX DETAIL",
            "ARCADE COLOR",
            "DISTANCE FOG",
            "UNLOCKABLES",
            "HD TEX PACKS",
            "DUMP TEXTURES",
            "SHOW FPS",
            "PRESET",
            "RESUME GAME",
        };
        const char* vals[kItemCount] = {
            s.fullscreen ? "FULLSCREEN" : "WINDOWED",
            kAspects[std::clamp(s.aspect_mode, 0, 1)],
            res_scale_label(s.res_scale),
            s.msaa_4x ? "4X MSAA (SMOOTH)" : "OFF",
            kFps[std::clamp(s.fps_mode, 0, 1)],
            kFilters[std::clamp(s.tex_filter, 0, 1)],
            kDetails[std::clamp(s.tex_detail, 0, 2)],
            kColors[std::clamp(s.color_mode, 0, 2)],
            kFog[std::clamp(s.fog_mode, 0, 2)],
            unlock_summary,
            s.hd_textures ? "ON (TEXTURES/)" : "OFF",
            s.dump_textures ? "ON (DUMP/)" : "OFF",
            s.show_fps ? "ON" : "OFF",
            "< CLASSIC | ARCADE >",
            "PRESS ESC / ENTER",
        };

        const int list_y = py + row_h + 9 * scale;
        for (int i = 0; i < kItemCount; ++i) {
            const int ry = list_y + i * row_h;
            const bool sel = (i == selected);
            if (sel) {
                fill_rect(px + 6 * scale, ry - 2 * scale, panel_w - 12 * scale, row_h - scale, 255, 195, 30, 235);
            }
            const SDL_Color lcol = sel ? SDL_Color{12, 16, 36, 255} : SDL_Color{220, 232, 255, 255};
            const SDL_Color vcol = sel ? SDL_Color{12, 16, 36, 255} : SDL_Color{255, 220, 95, 255};
            draw_text_cb(fill_rect, px + 12 * scale, ry, scale, labels[i], lcol);
            draw_text_cb(fill_rect, px + 152 * scale, ry, scale, vals[i], vcol);
        }

        const int foot_y = py + panel_h - row_h - 4 * scale;
        draw_text_cb(fill_rect, px + 10 * scale, foot_y, scale,
                     "ARROWS:CHANGE  ESC/F1:RESUME  ALT+ENT:FULL  Q:QUIT",
                     SDL_Color{160, 190, 240, 255});
    }
};

inline MenuState g_menu{};

}  // namespace qol
