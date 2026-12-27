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
    ASPECT_STRETCH = 2,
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
    DETAIL_ARCADE_HD = 0,
    DETAIL_CRISP = 1,
    DETAIL_ORIGINAL = 2,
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
    int res_scale = 5;              // 1=240p, 2=480p, 3=720p, 4=960p, 5=Native Window
    int fps_mode = FPS_SMOOTH_60;
    int tex_filter = FILTER_BILINEAR;
    int tex_detail = DETAIL_ARCADE_HD;
    int color_mode = COLOR_ARCADE_VIVID;
    int fog_mode = FOG_ARCADE_LIGHT;
    bool linear_present = true;
    bool show_fps = false;
    bool dump_textures = false;
    bool hd_textures = true;

    void apply_arcade_preset() {
        aspect_mode = ASPECT_16_9;
        res_scale = 5;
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
        fps_mode = FPS_ORIGINAL_30;
        tex_filter = FILTER_NEAREST;
        tex_detail = DETAIL_ORIGINAL;
        color_mode = COLOR_ORIGINAL_N64;
        fog_mode = FOG_ORIGINAL_N64;
        linear_present = false;
        hd_textures = false;
    }

    void resolve_render_size(int win_w, int win_h, int& out_w, int& out_h) const {
        if (res_scale >= 5) {
            int rw = std::max(320, win_w);
            int rh = std::max(240, win_h);
            if (aspect_mode != ASPECT_STRETCH) {
                float target = target_aspect();
                float cur = static_cast<float>(rw) / static_cast<float>(rh);
                if (cur > target) rw = std::max(320, static_cast<int>(rh * target + 0.5f));
                else rh = std::max(240, static_cast<int>(rw / target + 0.5f));
            }
            out_w = std::clamp(rw, 320, 3840);
            out_h = std::clamp(rh, 240, 2160);
            return;
        }
        const int s = std::clamp(res_scale, 1, 4);
        out_h = 240 * s;
        if (aspect_mode == ASPECT_16_9) {
            static constexpr int kWideW[4] = {426, 854, 1280, 1706};
            out_w = kWideW[s - 1];
        } else {
            out_w = 320 * s;
        }
    }

    int internal_height() const {
        return 240 * std::clamp(res_scale, 1, 4);
    }

    int internal_width() const {
        const int s = std::clamp(res_scale, 1, 4);
        if (aspect_mode == ASPECT_16_9) {
            static constexpr int kWideW[4] = {426, 854, 1280, 1706};
            return kWideW[s - 1];
        }
        return 320 * s;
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
    f << "fps_mode=" << s.fps_mode << "\n";
    f << "tex_filter=" << s.tex_filter << "\n";
    f << "tex_detail=" << s.tex_detail << "\n";
    f << "color_mode=" << s.color_mode << "\n";
    f << "fog_mode=" << s.fog_mode << "\n";
    f << "linear_present=" << (s.linear_present ? 1 : 0) << "\n";
    f << "show_fps=" << (s.show_fps ? 1 : 0) << "\n";
    f << "dump_textures=" << (s.dump_textures ? 1 : 0) << "\n";
    f << "hd_textures=" << (s.hd_textures ? 1 : 0) << "\n";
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
        else if (k == "aspect_mode") s.aspect_mode = std::clamp(v, 0, 2);
        else if (k == "res_scale") s.res_scale = std::clamp(v, 1, 5);
        else if (k == "fps_mode") s.fps_mode = std::clamp(v, 0, 1);
        else if (k == "tex_filter") s.tex_filter = std::clamp(v, 0, 1);
        else if (k == "tex_detail") s.tex_detail = std::clamp(v, 0, 2);
        else if (k == "color_mode") s.color_mode = std::clamp(v, 0, 2);
        else if (k == "fog_mode") s.fog_mode = std::clamp(v, 0, 2);
        else if (k == "linear_present") s.linear_present = (v != 0);
        else if (k == "show_fps") s.show_fps = (v != 0);
        else if (k == "dump_textures") s.dump_textures = (v != 0);
        else if (k == "hd_textures") s.hd_textures = (v != 0);
    }
    g_settings_gen.fetch_add(1, std::memory_order_release);
}

inline SDL_Rect compute_present_rect(int win_w, int win_h, const Settings& s) {
    if (win_w <= 0 || win_h <= 0) return SDL_Rect{0, 0, 640, 480};
    if (s.aspect_mode == ASPECT_STRETCH) {
        return SDL_Rect{0, 0, win_w, win_h};
    }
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
    static constexpr int kItemCount = 13;
    int selected = 0;
    uint32_t last_pad_nav_ms = 0;
    bool prev_toggle_btn = false;

    void adjust(int dir, Settings& s, SDL_Window* win) {
        bool changed = true;
        switch (selected) {
            case 0:  // Display Mode
                s.fullscreen = !s.fullscreen;
                SDL_SetWindowFullscreen(win, s.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                break;
            case 1:  // Aspect Ratio
                s.aspect_mode = (s.aspect_mode + (dir > 0 ? 1 : 2)) % 3;
                break;
            case 2:  // Internal Resolution Scale (1..5)
                s.res_scale = 1 + ((s.res_scale - 1 + (dir > 0 ? 1 : 4)) % 5);
                break;
            case 3:  // Frame Rate
                s.fps_mode = (s.fps_mode + 1) % 2;
                break;
            case 4:  // Texture Filtering
                s.tex_filter = (s.tex_filter + 1) % 2;
                break;
            case 5:  // Texture Detail
                s.tex_detail = (s.tex_detail + (dir > 0 ? 1 : 2)) % 3;
                break;
            case 6:  // Arcade Color & Lighting
                s.color_mode = (s.color_mode + (dir > 0 ? 1 : 2)) % 3;
                break;
            case 7:  // Distance Fog
                s.fog_mode = (s.fog_mode + (dir > 0 ? 1 : 2)) % 3;
                break;
            case 8:  // HD Texture Packs
                s.hd_textures = !s.hd_textures;
                break;
            case 9:  // Dump Textures
                s.dump_textures = !s.dump_textures;
                break;
            case 10: // Show FPS
                s.show_fps = !s.show_fps;
                break;
            case 11: // Preset toggle
                if (dir >= 0) s.apply_arcade_preset();
                else s.apply_classic_preset();
                break;
            case 12: // Resume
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
            bool now_open = !g_menu_open.load(std::memory_order_acquire);
            g_menu_open.store(now_open, std::memory_order_release);
            return true;
        }
        if (!g_menu_open.load(std::memory_order_acquire)) {
            return false;
        }
        if (key == SDLK_UP || key == SDLK_w) {
            selected = (selected + kItemCount - 1) % kItemCount;
            return true;
        }
        if (key == SDLK_DOWN || key == SDLK_s) {
            selected = (selected + 1) % kItemCount;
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
        if (key == SDLK_RETURN || key == SDLK_SPACE) {
            if (selected == 12) {
                g_menu_open.store(false, std::memory_order_release);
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
            g_menu_open.store(!g_menu_open.load(std::memory_order_acquire), std::memory_order_release);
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

        if (up) { selected = (selected + kItemCount - 1) % kItemCount; last_pad_nav_ms = now; }
        else if (dn) { selected = (selected + 1) % kItemCount; last_pad_nav_ms = now; }
        else if (lf) { adjust(-1, s, win); last_pad_nav_ms = now; }
        else if (rt) { adjust(+1, s, win); last_pad_nav_ms = now; }
        else if (btn_a) { adjust(selected == 12 ? 0 : +1, s, win); last_pad_nav_ms = now; }
        else if (btn_b) { g_menu_open.store(false, std::memory_order_release); last_pad_nav_ms = now; }
    }

    void render_cb(const RectFn& fill_rect, int win_w, int win_h, const Settings& s) const {
        if (!g_menu_open.load(std::memory_order_acquire)) return;

        fill_rect(0, 0, win_w, win_h, 4, 8, 22, 165);

        const int scale = std::clamp(win_h / 300, 1, 3);
        const int panel_w = std::min(win_w - 24, 360 * scale);
        const int row_h = 13 * scale;
        const int panel_h = std::min(win_h - 24, (kItemCount + 5) * row_h);
        const int px = (win_w - panel_w) / 2;
        const int py = (win_h - panel_h) / 2;

        fill_rect(px, py, panel_w, panel_h, 12, 22, 52, 238);
        // Gold border
        const int b = std::max(2, scale);
        fill_rect(px, py, panel_w, b, 255, 200, 40, 255);
        fill_rect(px, py + panel_h - b, panel_w, b, 255, 200, 40, 255);
        fill_rect(px, py, b, panel_h, 255, 200, 40, 255);
        fill_rect(px + panel_w - b, py, b, panel_h, 255, 200, 40, 255);

        // Header bar
        fill_rect(px + b, py + b, panel_w - 2 * b, row_h + 4 * scale, 185, 28, 36, 255);
        draw_text_cb(fill_rect, px + 10 * scale, py + 5 * scale, scale,
                     "CRUIS'N USA SETTINGS  [PAUSED]", SDL_Color{255, 235, 90, 255});

        static const char* kAspects[3] = {"16:9 WIDESCREEN", "4:3 ORIGINAL", "STRETCH"};
        static const char* kScales[5]  = {"1X (240P)", "2X (480P)", "3X (720P)", "4X (960P)", "NATIVE (GPU HD)"};
        static const char* kFps[2]     = {"SMOOTH 60 FPS", "ORIGINAL N64 (30)"};
        static const char* kFilters[2] = {"BILINEAR", "NEAREST"};
        static const char* kDetails[3] = {"ARCADE HD (2X)", "CRISP SHARP", "ORIGINAL N64"};
        static const char* kColors[3]  = {"ARCADE VIVID", "BALANCED", "ORIGINAL N64"};
        static const char* kFog[3]     = {"ARCADE LIGHT", "ORIGINAL N64", "OFF"};

        const char* labels[kItemCount] = {
            "DISPLAY MODE",
            "ASPECT RATIO",
            "RESOLUTION",
            "FRAME RATE",
            "TEX FILTERING",
            "TEX DETAIL",
            "ARCADE COLOR",
            "DISTANCE FOG",
            "HD TEX PACKS",
            "DUMP TEXTURES",
            "SHOW FPS",
            "PRESET",
            "RESUME GAME",
        };
        const char* vals[kItemCount] = {
            s.fullscreen ? "FULLSCREEN" : "WINDOWED",
            kAspects[std::clamp(s.aspect_mode, 0, 2)],
            kScales[std::clamp(s.res_scale - 1, 0, 4)],
            kFps[std::clamp(s.fps_mode, 0, 1)],
            kFilters[std::clamp(s.tex_filter, 0, 1)],
            kDetails[std::clamp(s.tex_detail, 0, 2)],
            kColors[std::clamp(s.color_mode, 0, 2)],
            kFog[std::clamp(s.fog_mode, 0, 2)],
            s.hd_textures ? "ON (TEXTURES/)" : "OFF",
            s.dump_textures ? "ON (DUMP/)" : "OFF",
            s.show_fps ? "ON" : "OFF",
            "< CLASSIC | ARCADE >",
            "PRESS ESC / ENTER",
        };

        const int list_y = py + row_h + 10 * scale;
        for (int i = 0; i < kItemCount; ++i) {
            const int ry = list_y + i * row_h;
            const bool sel = (i == selected);
            if (sel) {
                fill_rect(px + 6 * scale, ry - 2 * scale, panel_w - 12 * scale, row_h - scale, 255, 195, 30, 235);
            }
            const SDL_Color lcol = sel ? SDL_Color{12, 16, 36, 255} : SDL_Color{220, 232, 255, 255};
            const SDL_Color vcol = sel ? SDL_Color{12, 16, 36, 255} : SDL_Color{255, 220, 95, 255};
            draw_text_cb(fill_rect, px + 12 * scale, ry, scale, labels[i], lcol);
            draw_text_cb(fill_rect, px + 146 * scale, ry, scale, vals[i], vcol);
        }

        const int foot_y = py + panel_h - row_h - 4 * scale;
        draw_text_cb(fill_rect, px + 10 * scale, foot_y, scale,
                     "ARROWS:CHANGE  ESC/F1:RESUME  ALT+ENT:FULL  Q:QUIT",
                     SDL_Color{160, 190, 240, 255});
    }
};

inline MenuState g_menu{};

}  // namespace qol
