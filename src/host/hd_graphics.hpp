// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "qol_settings.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace hd {

struct CachedTex {
    int w = 0;
    int h = 0;
    int scale = 1;       // 1 = native, 2 = 2x Arcade HD procedural, N = external HD pack
    bool external = false;
    std::vector<uint32_t> pixels;  // RGBA8888 (R in bits 0..7, G 8..15, B 16..23, A 24..31 -> SDL_PIXELFORMAT_ABGR8888)
};

inline constexpr uint32_t pack_rgba(int r, int g, int b, int a) {
    return static_cast<uint32_t>(r & 0xFF)
         | (static_cast<uint32_t>(g & 0xFF) << 8)
         | (static_cast<uint32_t>(b & 0xFF) << 16)
         | (static_cast<uint32_t>(a & 0xFF) << 24);
}

struct FrameState {
    int w = 854;
    int h = 480;
    int scale = 2;
    int aspect_mode = qol::ASPECT_16_9;
    float x_offset = 0.0f;       // Centered 4:3 origin in HD pixels (for 2D UI)
    float scale_f = 2.0f;
    float wide_x_scale = 0.75f;  // Horizontal FOV correction for 3D perspective in 16:9
    bool drew_this_frame = false;

    std::vector<uint32_t> color;
    std::vector<float> zbuf;

    // Double-buffered completed frame shared with SDL presentation thread
    std::mutex present_mtx;
    int present_w = 854;
    int present_h = 480;
    std::vector<uint32_t> present_color;
    bool present_ready = false;

    void configure(const qol::Settings& s) {
        const int nw = s.internal_width();
        const int nh = s.internal_height();
        scale = std::clamp(s.res_scale, 1, 4);
        aspect_mode = s.aspect_mode;
        scale_f = static_cast<float>(scale);
        x_offset = static_cast<float>(nw - 320 * scale) * 0.5f;
        wide_x_scale = (aspect_mode == qol::ASPECT_16_9) ? (320.0f * scale_f / static_cast<float>(nw)) : 1.0f;
        if (w != nw || h != nh || static_cast<int>(color.size()) != nw * nh) {
            w = nw;
            h = nh;
            color.assign(static_cast<size_t>(w) * h, pack_rgba(0, 0, 0, 255));
            zbuf.assign(static_cast<size_t>(w) * h, 1e9f);
        }
    }

    void begin_dl(const qol::Settings& s) {
        configure(s);
        std::fill(zbuf.begin(), zbuf.end(), 1e9f);
        drew_this_frame = true;
    }

    void commit_from_hd() {
        {
            std::lock_guard<std::mutex> lk(present_mtx);
            if (present_w != w || present_h != h || present_color.size() != color.size()) {
                present_w = w;
                present_h = h;
                present_color.resize(color.size());
            }
            std::memcpy(present_color.data(), color.data(), color.size() * sizeof(uint32_t));
            present_ready = true;
        }
        // Clear working color buffer so 16:9 side margins never linger when transitioning to 4:3 menus.
        std::fill(color.begin(), color.end(), pack_rgba(0, 0, 0, 255));
    }

    // Keep the guest 320x240 RGBA5551 framebuffer in RDRAM populated so in-game pause snapshots work.
    void downsample_to_rdram(uint8_t* rdram, uint32_t cimg_phys) const {
        if (!rdram || cimg_phys < 0x00100000u || cimg_phys + 320u * 240u * 2u > 0x00800000u) return;
        const int ox = static_cast<int>(x_offset);
        const int s = std::max(1, scale);
        const int half = s / 2;
        for (int y = 0; y < 240; ++y) {
            int sy = std::clamp(y * s + half, 0, h - 1);
            const uint32_t* src_row = &color[static_cast<size_t>(sy) * w];
            for (int x = 0; x < 320; ++x) {
                int sx = std::clamp(ox + x * s + half, 0, w - 1);
                uint32_t c = src_row[sx];
                uint16_t r5 = static_cast<uint16_t>((c & 0xFFu) >> 3);
                uint16_t g5 = static_cast<uint16_t>(((c >> 8) & 0xFFu) >> 3);
                uint16_t b5 = static_cast<uint16_t>(((c >> 16) & 0xFFu) >> 3);
                uint16_t px5551 = static_cast<uint16_t>((r5 << 11) | (g5 << 6) | (b5 << 1) | 1u);
                uint32_t off = (cimg_phys + static_cast<uint32_t>((y * 320 + x) * 2)) ^ 2u;
                *reinterpret_cast<uint16_t*>(&rdram[off]) = px5551;
            }
        }
    }

    void commit_from_legacy_fb(const uint16_t* fb320, const qol::Settings& s) {
        configure(s);
        std::fill(color.begin(), color.end(), pack_rgba(0, 0, 0, 255));
        const int ox = static_cast<int>(x_offset);
        for (int y = 0; y < 240; ++y) {
            for (int x = 0; x < 320; ++x) {
                uint16_t px = fb320[y * 320 + x];
                int r = ((px >> 11) & 0x1F) * 255 / 31;
                int g = ((px >> 6) & 0x1F) * 255 / 31;
                int b = ((px >> 1) & 0x1F) * 255 / 31;
                uint32_t rgba = pack_rgba(r, g, b, 255);
                for (int sy = 0; sy < scale; ++sy) {
                    int dy = y * scale + sy;
                    if (dy < 0 || dy >= h) continue;
                    uint32_t* row = &color[static_cast<size_t>(dy) * w];
                    for (int sx = 0; sx < scale; ++sx) {
                        int dx = ox + x * scale + sx;
                        if (dx >= 0 && dx < w) row[dx] = rgba;
                    }
                }
            }
        }
        commit_from_hd();
    }
};

inline FrameState g_hd{};

// Fast Arcade Color Grading: vibrant Midway arcade CRT saturation & crisp contrast curve.
inline void apply_arcade_grade(int& r, int& g, int& b, int color_mode) {
    if (color_mode == qol::COLOR_ORIGINAL_N64) return;
    // Slight contrast lift + saturation boost (pure integer math for speed!)
    const int luma = (77 * r + 150 * g + 29 * b) >> 8;
    const int sat_num = (color_mode == qol::COLOR_ARCADE_VIVID) ? 316 : 284;  // ~1.23x vs ~1.11x
    r = luma + (((r - luma) * sat_num) >> 8);
    g = luma + (((g - luma) * sat_num) >> 8);
    b = luma + (((b - luma) * sat_num) >> 8);
    if (color_mode == qol::COLOR_ARCADE_VIVID) {
        // Gentle punchy contrast + bright specular lift
        r = ((r - 120) * 276 >> 8) + 125;
        g = ((g - 120) * 276 >> 8) + 125;
        b = ((b - 120) * 276 >> 8) + 125;
    }
    r = std::clamp(r, 0, 255);
    g = std::clamp(g, 0, 255);
    b = std::clamp(b, 0, 255);
}

// Lightweight uncompressed 24-bit/32-bit BMP loader & dumper (zero external image library needed).
inline bool load_bmp_rgba(const std::string& path, CachedTex& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    uint8_t hdr[54];
    if (!f.read(reinterpret_cast<char*>(hdr), 54)) return false;
    if (hdr[0] != 'B' || hdr[1] != 'M') return false;
    uint32_t data_off = hdr[10] | (hdr[11] << 8) | (hdr[12] << 16) | (hdr[13] << 24);
    int32_t w = static_cast<int32_t>(hdr[18] | (hdr[19] << 8) | (hdr[20] << 16) | (hdr[21] << 24));
    int32_t h = static_cast<int32_t>(hdr[22] | (hdr[23] << 8) | (hdr[24] << 16) | (hdr[25] << 24));
    uint16_t bpp = hdr[28] | (hdr[29] << 8);
    uint32_t comp = hdr[30] | (hdr[31] << 8) | (hdr[32] << 16) | (hdr[33] << 24);
    if (comp != 0 || (bpp != 24 && bpp != 32) || w <= 0 || w > 2048 || std::abs(h) <= 0 || std::abs(h) > 2048) {
        return false;
    }
    const bool top_down = (h < 0);
    const int abs_h = std::abs(h);
    const int bytes_pp = bpp / 8;
    const int stride = ((w * bytes_pp + 3) & ~3);
    std::vector<uint8_t> raw(static_cast<size_t>(stride) * abs_h);
    f.seekg(data_off);
    if (!f.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()))) return false;

    out.w = w;
    out.h = abs_h;
    out.external = true;
    out.pixels.resize(static_cast<size_t>(w) * abs_h);
    for (int y = 0; y < abs_h; ++y) {
        int src_y = top_down ? y : (abs_h - 1 - y);
        const uint8_t* row = &raw[static_cast<size_t>(src_y) * stride];
        for (int x = 0; x < w; ++x) {
            uint8_t b = row[x * bytes_pp + 0];
            uint8_t g = row[x * bytes_pp + 1];
            uint8_t r = row[x * bytes_pp + 2];
            uint8_t a = (bytes_pp == 4) ? row[x * bytes_pp + 3] : 255;
            out.pixels[static_cast<size_t>(y) * w + x] = pack_rgba(r, g, b, a);
        }
    }
    return true;
}

inline void save_bmp_rgba(const std::string& path, int w, int h, const std::vector<uint32_t>& px) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return;
    const uint32_t img_size = static_cast<uint32_t>(w * h * 4);
    const uint32_t file_size = 54u + img_size;
    uint8_t hdr[54] = {};
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = file_size & 0xFF; hdr[3] = (file_size >> 8) & 0xFF;
    hdr[4] = (file_size >> 16) & 0xFF; hdr[5] = (file_size >> 24) & 0xFF;
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = w & 0xFF; hdr[19] = (w >> 8) & 0xFF; hdr[20] = (w >> 16) & 0xFF; hdr[21] = (w >> 24) & 0xFF;
    int32_t neg_h = -h;  // top-down 32-bit BGRA
    hdr[22] = neg_h & 0xFF; hdr[23] = (neg_h >> 8) & 0xFF; hdr[24] = (neg_h >> 16) & 0xFF; hdr[25] = (neg_h >> 24) & 0xFF;
    hdr[26] = 1;
    hdr[28] = 32;
    hdr[34] = img_size & 0xFF; hdr[35] = (img_size >> 8) & 0xFF;
    hdr[36] = (img_size >> 16) & 0xFF; hdr[37] = (img_size >> 24) & 0xFF;
    f.write(reinterpret_cast<const char*>(hdr), 54);
    std::vector<uint8_t> row(static_cast<size_t>(w) * 4);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint32_t c = px[static_cast<size_t>(y) * w + x];
            row[x * 4 + 0] = (c >> 16) & 0xFF;  // B
            row[x * 4 + 1] = (c >> 8) & 0xFF;   // G
            row[x * 4 + 2] = c & 0xFF;          // R
            row[x * 4 + 3] = (c >> 24) & 0xFF;  // A
        }
        f.write(reinterpret_cast<const char*>(row.data()), static_cast<std::streamsize>(row.size()));
    }
}

// Procedural 2x Arcade HD upscaler: EPX edge-aware reconstruction + crisp unsharp-mask detail boost!
inline void upscale_arcade_hd_2x(const std::vector<uint32_t>& src, int w, int h, int detail_mode,
                                 std::vector<uint32_t>& dst) {
    const int dw = w * 2;
    const int dh = h * 2;
    dst.resize(static_cast<size_t>(dw) * dh);

    auto at = [&](int x, int y) -> uint32_t {
        x = std::clamp(x, 0, w - 1);
        y = std::clamp(y, 0, h - 1);
        return src[static_cast<size_t>(y) * w + x];
    };
    auto color_close = [](uint32_t a, uint32_t b) -> bool {
        int dr = std::abs(int(a & 0xFF) - int(b & 0xFF));
        int dg = std::abs(int((a >> 8) & 0xFF) - int((b >> 8) & 0xFF));
        int db = std::abs(int((a >> 16) & 0xFF) - int((b >> 16) & 0xFF));
        int da = std::abs(int((a >> 24) & 0xFF) - int((b >> 24) & 0xFF));
        return (dr + dg + db) < 42 && da < 48;
    };
    auto blend = [](uint32_t c0, uint32_t c1, int w0, int w1) -> uint32_t {
        int tot = w0 + w1;
        int r = (int(c0 & 0xFF) * w0 + int(c1 & 0xFF) * w1) / tot;
        int g = (int((c0 >> 8) & 0xFF) * w0 + int((c1 >> 8) & 0xFF) * w1) / tot;
        int b = (int((c0 >> 16) & 0xFF) * w0 + int((c1 >> 16) & 0xFF) * w1) / tot;
        int a = (int((c0 >> 24) & 0xFF) * w0 + int((c1 >> 24) & 0xFF) * w1) / tot;
        return pack_rgba(r, g, b, a);
    };

    // Pass 1: Edge-preserving Scale2x/EPX smooth-blended reconstruction
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint32_t P = at(x, y);
            uint32_t A = at(x, y - 1);
            uint32_t B = at(x + 1, y);
            uint32_t C = at(x - 1, y);
            uint32_t D = at(x, y + 1);

            uint32_t q0 = P, q1 = P, q2 = P, q3 = P;
            if (!color_close(C, B) && !color_close(A, D)) {
                if (color_close(C, A)) q0 = blend(P, C, 1, 2);
                if (color_close(A, B)) q1 = blend(P, B, 1, 2);
                if (color_close(D, C)) q2 = blend(P, C, 1, 2);
                if (color_close(B, D)) q3 = blend(P, B, 1, 2);
            } else {
                // Soften sub-pixel gradients on roads & skies
                q0 = blend(P, blend(A, C, 1, 1), 3, 1);
                q1 = blend(P, blend(A, B, 1, 1), 3, 1);
                q2 = blend(P, blend(D, C, 1, 1), 3, 1);
                q3 = blend(P, blend(D, B, 1, 1), 3, 1);
            }
            dst[static_cast<size_t>(y * 2) * dw + (x * 2)] = q0;
            dst[static_cast<size_t>(y * 2) * dw + (x * 2 + 1)] = q1;
            dst[static_cast<size_t>(y * 2 + 1) * dw + (x * 2)] = q2;
            dst[static_cast<size_t>(y * 2 + 1) * dw + (x * 2 + 1)] = q3;
        }
    }

    // Pass 2: Subtle Arcade unsharp-mask detail enhancement (crisp lettering, road grain, car decals)
    const int strength = (detail_mode == qol::DETAIL_ARCADE_HD) ? 72 : 44;  // /256
    std::vector<uint32_t> sharp(dst.size());
    for (int y = 0; y < dh; ++y) {
        int ym = std::max(0, y - 1);
        int yp = std::min(dh - 1, y + 1);
        for (int x = 0; x < dw; ++x) {
            int xm = std::max(0, x - 1);
            int xp = std::min(dw - 1, x + 1);
            uint32_t c = dst[static_cast<size_t>(y) * dw + x];
            uint32_t n0 = dst[static_cast<size_t>(ym) * dw + x];
            uint32_t n1 = dst[static_cast<size_t>(yp) * dw + x];
            uint32_t n2 = dst[static_cast<size_t>(y) * dw + xm];
            uint32_t n3 = dst[static_cast<size_t>(y) * dw + xp];
            int cr = c & 0xFF, cg = (c >> 8) & 0xFF, cb = (c >> 16) & 0xFF, ca = (c >> 24) & 0xFF;
            int ar = ((n0 & 0xFF) + (n1 & 0xFF) + (n2 & 0xFF) + (n3 & 0xFF)) >> 2;
            int ag = (((n0 >> 8) & 0xFF) + ((n1 >> 8) & 0xFF) + ((n2 >> 8) & 0xFF) + ((n3 >> 8) & 0xFF)) >> 2;
            int ab = (((n0 >> 16) & 0xFF) + ((n1 >> 16) & 0xFF) + ((n2 >> 16) & 0xFF) + ((n3 >> 16) & 0xFF)) >> 2;
            int or_ = std::clamp(cr + (((cr - ar) * strength) >> 8), 0, 255);
            int og_ = std::clamp(cg + (((cg - ag) * strength) >> 8), 0, 255);
            int ob_ = std::clamp(cb + (((cb - ab) * strength) >> 8), 0, 255);
            sharp[static_cast<size_t>(y) * dw + x] = pack_rgba(or_, og_, ob_, ca);
        }
    }
    dst.swap(sharp);
}

struct TexCache {
    std::unordered_map<uint64_t, CachedTex> map;
    std::unordered_set<uint64_t> dumped;
    uint32_t cached_gen = 0;

    static inline uint64_t fnv_mix(uint64_t h, uint64_t v) {
        return (h ^ v) * 1099511628211ull;
    }

    template <typename TileT, typename SampleFn>
    const CachedTex& fetch(const TileT& tile, int w, int h,
                           const uint8_t* tmem, const uint16_t* tlut, bool tlut_loaded,
                           const qol::Settings& s, SampleFn&& sample_native) {
        const uint32_t gen = qol::g_settings_gen.load(std::memory_order_relaxed);
        if (gen != cached_gen || map.size() > 768) {
            map.clear();
            cached_gen = gen;
        }

        // Hash tile format + active TMEM slice + TLUT (if paletted)
        uint32_t base_bytes = (tile.tmem * 8u) & 0xFFFu;
        uint32_t row_bytes = tile.line * 8u;
        if (row_bytes == 0) {
            if (tile.siz == 2) row_bytes = static_cast<uint32_t>(w * 2);
            else if (tile.siz == 1) row_bytes = static_cast<uint32_t>(w);
            else if (tile.siz == 0) row_bytes = static_cast<uint32_t>((w + 1) / 2);
            else row_bytes = static_cast<uint32_t>(w * 4);
        }
        uint32_t span = std::min<uint32_t>(4096u, row_bytes * static_cast<uint32_t>(h));
        uint64_t key = 14695981039346656037ull;
        key = fnv_mix(key, (uint64_t(tile.fmt) << 24) | (uint64_t(tile.siz) << 16) | (uint64_t(w) << 8) | uint64_t(h));
        key = fnv_mix(key, (uint64_t(tile.pal) << 16) | uint64_t(row_bytes));
        for (uint32_t i = 0; i < span; i += 4) {
            uint32_t idx = (base_bytes + i) & 0xFFCu;
            uint32_t word;
            std::memcpy(&word, tmem + idx, 4);
            key = fnv_mix(key, word);
        }
        if (tile.fmt == 2 && tlut_loaded) {
            int p_off = (tile.siz == 0) ? ((tile.pal * 16) & 0xFF) : 0;
            int p_cnt = (tile.siz == 0) ? 16 : 256;
            for (int i = 0; i < p_cnt; i += 2) {
                uint32_t pair = uint32_t(tlut[(p_off + i) & 0xFF]) | (uint32_t(tlut[(p_off + i + 1) & 0xFF]) << 16);
                key = fnv_mix(key, pair);
            }
        }

        auto it = map.find(key);
        if (it != map.end()) {
            return it->second;
        }

        // Decode native N64 texels once
        std::vector<uint32_t> native(static_cast<size_t>(w) * h);
        for (int v = 0; v < h; ++v) {
            for (int u = 0; u < w; ++u) {
                uint8_t r = 0, g = 0, b = 0, a = 255;
                sample_native(u, v, r, g, b, a);
                native[static_cast<size_t>(v) * w + u] = pack_rgba(r, g, b, a);
            }
        }

        // Optional dump for HD texture pack creators
        if (s.dump_textures && dumped.insert(key).second) {
            std::error_code ec;
            std::filesystem::create_directories("textures_dump", ec);
            char name[96];
            std::snprintf(name, sizeof(name), "textures_dump/%016llx_%dx%d.bmp",
                          static_cast<unsigned long long>(key), w, h);
            save_bmp_rgba(name, w, h, native);
        }

        CachedTex entry;
        bool loaded_ext = false;
        if (s.hd_textures) {
            char name[96];
            std::snprintf(name, sizeof(name), "textures/%016llx.bmp", static_cast<unsigned long long>(key));
            loaded_ext = load_bmp_rgba(name, entry);
            if (loaded_ext) {
                entry.scale = std::max(1, entry.w / std::max(1, w));
            }
        }

        if (!loaded_ext) {
            if (s.tex_detail != qol::DETAIL_ORIGINAL && w >= 4 && h >= 4 && w <= 256 && h <= 256) {
                entry.w = w * 2;
                entry.h = h * 2;
                entry.scale = 2;
                upscale_arcade_hd_2x(native, w, h, s.tex_detail, entry.pixels);
            } else {
                entry.w = w;
                entry.h = h;
                entry.scale = 1;
                entry.pixels = std::move(native);
            }
        }

        auto [ins_it, _] = map.emplace(key, std::move(entry));
        return ins_it->second;
    }
};

inline TexCache g_tex_cache{};

inline int wrap_coord_hd(int c, int size, uint8_t cm, uint8_t mask, int scale) {
    if (size <= 0) return 0;
    if (cm & 2) {  // G_TX_CLAMP
        return std::clamp(c, 0, size - 1);
    }
    int m = (mask > 0) ? ((1 << mask) * scale) : size;
    if (m <= 0) m = size;
    int period = (cm & 1) ? (m * 2) : m;
    int wrapped;
    if ((period & (period - 1)) == 0) {
        wrapped = static_cast<int>(static_cast<unsigned>(c) & static_cast<unsigned>(period - 1));
    } else {
        wrapped = c % period;
        if (wrapped < 0) wrapped += period;
    }
    if ((cm & 1) && wrapped >= m) {
        wrapped = period - 1 - wrapped;
    }
    return wrapped < size ? wrapped : (size - 1);
}

inline void sample_cached_tex(const CachedTex& tex, float u_nat, float v_nat,
                              uint8_t cms, uint8_t cmt, uint8_t masks, uint8_t maskt,
                              bool bilinear,
                              uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
    const float sf = static_cast<float>(tex.scale);
    const float uf = u_nat * sf;
    const float vf = v_nat * sf;

    if (!bilinear) {
        int ui = wrap_coord_hd(static_cast<int>(std::floor(uf)), tex.w, cms, masks, tex.scale);
        int vi = wrap_coord_hd(static_cast<int>(std::floor(vf)), tex.h, cmt, maskt, tex.scale);
        uint32_t c = tex.pixels[static_cast<size_t>(vi) * tex.w + ui];
        r = c & 0xFF; g = (c >> 8) & 0xFF; b = (c >> 16) & 0xFF; a = (c >> 24) & 0xFF;
        return;
    }

    // Center-aligned 4-tap bilinear filtering
    float u0f = std::floor(uf - 0.5f);
    float v0f = std::floor(vf - 0.5f);
    int fu = std::clamp(static_cast<int>((uf - 0.5f - u0f) * 256.0f), 0, 256);
    int fv = std::clamp(static_cast<int>((vf - 0.5f - v0f) * 256.0f), 0, 256);
    int iu = 256 - fu;
    int iv = 256 - fv;

    int u0 = wrap_coord_hd(static_cast<int>(u0f), tex.w, cms, masks, tex.scale);
    int u1 = wrap_coord_hd(static_cast<int>(u0f) + 1, tex.w, cms, masks, tex.scale);
    int v0 = wrap_coord_hd(static_cast<int>(v0f), tex.h, cmt, maskt, tex.scale);
    int v1 = wrap_coord_hd(static_cast<int>(v0f) + 1, tex.h, cmt, maskt, tex.scale);

    uint32_t c00 = tex.pixels[static_cast<size_t>(v0) * tex.w + u0];
    uint32_t c10 = tex.pixels[static_cast<size_t>(v0) * tex.w + u1];
    uint32_t c01 = tex.pixels[static_cast<size_t>(v1) * tex.w + u0];
    uint32_t c11 = tex.pixels[static_cast<size_t>(v1) * tex.w + u1];

    int w00 = iu * iv;
    int w10 = fu * iv;
    int w01 = iu * fv;
    int w11 = fu * fv;

    r = static_cast<uint8_t>(((int(c00 & 0xFF) * w00) + (int(c10 & 0xFF) * w10) + (int(c01 & 0xFF) * w01) + (int(c11 & 0xFF) * w11)) >> 16);
    g = static_cast<uint8_t>(((int((c00 >> 8) & 0xFF) * w00) + (int((c10 >> 8) & 0xFF) * w10) + (int((c01 >> 8) & 0xFF) * w01) + (int((c11 >> 8) & 0xFF) * w11)) >> 16);
    b = static_cast<uint8_t>(((int((c00 >> 16) & 0xFF) * w00) + (int((c10 >> 16) & 0xFF) * w10) + (int((c01 >> 16) & 0xFF) * w01) + (int((c11 >> 16) & 0xFF) * w11)) >> 16);
    a = static_cast<uint8_t>(((int((c00 >> 24) & 0xFF) * w00) + (int((c10 >> 24) & 0xFF) * w10) + (int((c01 >> 24) & 0xFF) * w01) + (int((c11 >> 24) & 0xFF) * w11)) >> 16);
}

}  // namespace hd
