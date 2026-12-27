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
    uint64_t hash = 0;
    int w = 0;
    int h = 0;
    int scale = 1;       // 1 = native, 2 = 2x Arcade HD procedural, N = external HD pack
    bool external = false;
    std::vector<uint32_t> pixels;  // RGBA8888 (R in bits 0..7, G 8..15, B 16..23, A 24..31)
};

struct PendingTexUpload {
    uint64_t hash = 0;
    int w = 0;
    int h = 0;
    std::vector<uint32_t> pixels;
};

inline constexpr uint32_t pack_rgba(int r, int g, int b, int a) {
    return static_cast<uint32_t>(r & 0xFF)
         | (static_cast<uint32_t>(g & 0xFF) << 8)
         | (static_cast<uint32_t>(b & 0xFF) << 16)
         | (static_cast<uint32_t>(a & 0xFF) << 24);
}

// Fast Arcade Color Grading: vibrant Midway arcade CRT saturation & crisp contrast curve.
inline void apply_arcade_grade(int& r, int& g, int& b, int color_mode) {
    if (color_mode == qol::COLOR_ORIGINAL_N64) return;
    const int luma = (77 * r + 150 * g + 29 * b) >> 8;
    const int sat_num = (color_mode == qol::COLOR_ARCADE_VIVID) ? 316 : 284;
    r = luma + (((r - luma) * sat_num) >> 8);
    g = luma + (((g - luma) * sat_num) >> 8);
    b = luma + (((b - luma) * sat_num) >> 8);
    if (color_mode == qol::COLOR_ARCADE_VIVID) {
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
    int32_t neg_h = -h;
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
            row[x * 4 + 0] = (c >> 16) & 0xFF;
            row[x * 4 + 1] = (c >> 8) & 0xFF;
            row[x * 4 + 2] = c & 0xFF;
            row[x * 4 + 3] = (c >> 24) & 0xFF;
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

    const int strength = (detail_mode == qol::DETAIL_ARCADE_HD) ? 72 : 44;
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
    int cached_detail = -1;
    bool cached_hd_packs = true;

    std::mutex upload_mtx;
    bool gpu_reset_requested = false;
    std::vector<PendingTexUpload> pending_uploads;

    static inline uint64_t fnv_mix(uint64_t h, uint64_t v) {
        return (h ^ v) * 1099511628211ull;
    }

    void drain_uploads(bool& reset_gpu, std::vector<PendingTexUpload>& out) {
        std::lock_guard<std::mutex> lk(upload_mtx);
        reset_gpu = gpu_reset_requested;
        gpu_reset_requested = false;
        out.swap(pending_uploads);
    }

    template <typename TileT, typename SampleFn>
    const CachedTex& fetch(const TileT& tile, int w, int h,
                           const uint8_t* tmem, const uint16_t* tlut, bool tlut_loaded,
                           const qol::Settings& s, SampleFn&& sample_native) {
        if (cached_detail != s.tex_detail || cached_hd_packs != s.hd_textures || map.size() > 1024) {
            map.clear();
            cached_detail = s.tex_detail;
            cached_hd_packs = s.hd_textures;
            std::lock_guard<std::mutex> lk(upload_mtx);
            gpu_reset_requested = true;
            pending_uploads.clear();
        }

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
        if (key == 0) key = 1;

        auto it = map.find(key);
        if (it != map.end()) {
            return it->second;
        }

        std::vector<uint32_t> native(static_cast<size_t>(w) * h);
        for (int v = 0; v < h; ++v) {
            for (int u = 0; u < w; ++u) {
                uint8_t r = 0, g = 0, b = 0, a = 255;
                sample_native(u, v, r, g, b, a);
                native[static_cast<size_t>(v) * w + u] = pack_rgba(r, g, b, a);
            }
        }

        if (s.dump_textures && dumped.insert(key).second) {
            std::error_code ec;
            std::filesystem::create_directories("textures_dump", ec);
            char name[96];
            std::snprintf(name, sizeof(name), "textures_dump/%016llx_%dx%d.bmp",
                          static_cast<unsigned long long>(key), w, h);
            save_bmp_rgba(name, w, h, native);
        }

        CachedTex entry;
        entry.hash = key;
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

        {
            std::lock_guard<std::mutex> lk(upload_mtx);
            pending_uploads.push_back(PendingTexUpload{key, entry.w, entry.h, entry.pixels});
        }

        auto [ins_it, _] = map.emplace(key, std::move(entry));
        return ins_it->second;
    }
};

inline TexCache g_tex_cache{};

}  // namespace hd
