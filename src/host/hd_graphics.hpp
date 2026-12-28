// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "qol_settings.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace hd {

struct CachedTex {
    uint64_t hash = 0;
    int w = 0;
    int h = 0;
    int scale = 1;       // 1 = native, 2 = 2x crisp, 4 = 4x Arcade HD super-res, N = external HD pack
    bool external = false;
    bool is_cutout = false;  // True for 1-bit alpha sprites (trees, signs, start/finish ladies, HUD)
    std::vector<uint32_t> pixels;  // RGBA8888 (R in bits 0..7, G 8..15, B 16..23, A 24..31)
};

struct PendingTexUpload {
    uint64_t hash = 0;
    uint32_t gen = 0;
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

// Asynchronous background texture dumper so Dump Textures NEVER stutters gameplay!
class AsyncDumpWorker {
    struct Job {
        std::string path;
        int w = 0, h = 0;
        std::vector<uint32_t> pixels;
    };
    std::mutex mtx;
    std::condition_variable cv;
    std::deque<Job> queue;
    bool started = false;
    bool dir_created = false;

    void worker_loop() {
        for (;;) {
            Job job;
            {
                std::unique_lock<std::mutex> lk(mtx);
                cv.wait(lk, [&] { return !queue.empty(); });
                job = std::move(queue.front());
                queue.pop_front();
            }
            if (!dir_created) {
                std::error_code ec;
                std::filesystem::create_directories("textures_dump", ec);
                dir_created = true;
            }
            save_bmp_rgba(job.path, job.w, job.h, job.pixels);
            // Pace disk writes gently so Dump Textures never contends with game/audio threads on NTFS
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
    }

public:
    void enqueue(std::string path, int w, int h, std::vector<uint32_t> pixels) {
        std::lock_guard<std::mutex> lk(mtx);
        if (!started) {
            started = true;
            std::thread(&AsyncDumpWorker::worker_loop, this).detach();
        }
        if (queue.size() < 512) {
            queue.push_back(Job{std::move(path), w, h, std::move(pixels)});
            cv.notify_one();
        }
    }
};

// Inpaint/bleed opaque RGB into adjacent fully-transparent texels (alpha remains 0).
// Eliminates dark/white border fringes around trees, signs, and digitized sprites!
inline void bleed_transparent_rgb(std::vector<uint32_t>& px, int w, int h) {
    const size_t n = static_cast<size_t>(w) * h;
    std::vector<uint8_t> valid(n, 0);
    for (size_t i = 0; i < n; ++i) {
        if (((px[i] >> 24) & 0xFFu) > 16u) valid[i] = 1;
    }
    std::vector<uint32_t> next = px;
    std::vector<uint8_t> next_valid = valid;
    for (int pass = 0; pass < 2; ++pass) {
        bool changed = false;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y) * w + x;
                if (valid[idx]) continue;
                int sr = 0, sg = 0, sb = 0, cnt = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    int ny = y + dy;
                    if (ny < 0 || ny >= h) continue;
                    for (int dx = -1; dx <= 1; ++dx) {
                        int nx = x + dx;
                        if (nx < 0 || nx >= w) continue;
                        size_t nidx = static_cast<size_t>(ny) * w + nx;
                        if (!valid[nidx]) continue;
                        uint32_t c = px[nidx];
                        int wt = (dx == 0 || dy == 0) ? 2 : 1;
                        sr += int(c & 0xFFu) * wt;
                        sg += int((c >> 8) & 0xFFu) * wt;
                        sb += int((c >> 16) & 0xFFu) * wt;
                        cnt += wt;
                    }
                }
                if (cnt > 0) {
                    int a = int((px[idx] >> 24) & 0xFFu);
                    next[idx] = pack_rgba(sr / cnt, sg / cnt, sb / cnt, a);
                    next_valid[idx] = 1;
                    changed = true;
                }
            }
        }
        px.swap(next);
        valid.swap(next_valid);
        next = px;
        next_valid = valid;
        if (!changed) break;
    }
}

// Gentle edge-preserving 5-bit N64 RGB de-bander:
// Smooths tiny 8-step RGBA5551 color quantization bands on skin/faces/car paint
// while preserving 100% of real edges and details before super-resolution!
inline void deband_5bit_gentle(std::vector<uint32_t>& px, int w, int h) {
    std::vector<uint32_t> out(px.size());
    const uint32_t* sp = px.data();
    uint32_t* dp = out.data();
    for (int y = 0; y < h; ++y) {
        const uint32_t* rm = sp + static_cast<size_t>(y > 0 ? y - 1 : 0) * w;
        const uint32_t* rc = sp + static_cast<size_t>(y) * w;
        const uint32_t* rp = sp + static_cast<size_t>(y + 1 < h ? y + 1 : h - 1) * w;
        uint32_t* ro = dp + static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            int xm = x > 0 ? x - 1 : 0;
            int xp = x + 1 < w ? x + 1 : w - 1;
            uint32_t c = rc[x];
            int cr = c & 0xFF, cg = (c >> 8) & 0xFF, cb = (c >> 16) & 0xFF, ca = (c >> 24) & 0xFF;
            int sr = cr * 4, sg = cg * 4, sb = cb * 4, sw = 4;
            uint32_t nb[4] = {rm[x], rp[x], rc[xm], rc[xp]};
            for (int k = 0; k < 4; ++k) {
                uint32_t n = nb[k];
                int nr = n & 0xFF, ng = (n >> 8) & 0xFF, nb_ = (n >> 16) & 0xFF, na = (n >> 24) & 0xFF;
                if (std::abs(na - ca) > 24) continue;
                if (std::abs(nr - cr) <= 14 && std::abs(ng - cg) <= 14 && std::abs(nb_ - cb) <= 14) {
                    sr += nr; sg += ng; sb += nb_; sw += 1;
                }
            }
            ro[x] = pack_rgba((sr + sw / 2) / sw, (sg + sw / 2) / sw, (sb + sw / 2) / sw, ca);
        }
    }
    px.swap(out);
}

// Perceptual YUV+Alpha color distance for directional edge reconstruction (xBR-inspired)
inline int yuv_dist(uint32_t c1, uint32_t c2) {
    int dr = int(c1 & 0xFF) - int(c2 & 0xFF);
    int dg = int((c1 >> 8) & 0xFF) - int((c2 >> 8) & 0xFF);
    int db = int((c1 >> 16) & 0xFF) - int((c2 >> 16) & 0xFF);
    int da = int((c1 >> 24) & 0xFF) - int((c2 >> 24) & 0xFF);
    int dy = (dr * 3 + dg * 6 + db) >> 3;
    int du = (db - dr) >> 2;
    int dv = (dr - dg) >> 2;
    return std::abs(dy) * 4 + std::abs(du) * 2 + std::abs(dv) * 2 + std::abs(da) * 4;
}

inline uint32_t lerp_rgba(uint32_t a, uint32_t b, int num, int den) {
    int inv = den - num;
    int r = (int(a & 0xFF) * inv + int(b & 0xFF) * num + den / 2) / den;
    int g = (int((a >> 8) & 0xFF) * inv + int((b >> 8) & 0xFF) * num + den / 2) / den;
    int bl = (int((a >> 16) & 0xFF) * inv + int((b >> 16) & 0xFF) * num + den / 2) / den;
    int al = (int((a >> 24) & 0xFF) * inv + int((b >> 24) & 0xFF) * num + den / 2) / den;
    return pack_rgba(r, g, bl, al);
}

// Clean Anti-Aliased Directional 2x Upscaler (xBR-style curvature reconstruction + Mitchell smooth fallback).
// Turns square N64 pixels on cars, stripes, flags, hair, limbs, and signs into smooth curves
// with ZERO blockiness and ZERO pixel-grid exaggeration!
inline void upscale_directional_2x(const std::vector<uint32_t>& src, int w, int h,
                                   bool is_cutout, std::vector<uint32_t>& dst) {
    const int dw = w * 2;
    const int dh = h * 2;
    dst.resize(static_cast<size_t>(dw) * dh);
    const uint32_t* sp = src.data();
    uint32_t* dp = dst.data();

    auto at_raw = [&](int x, int y) -> uint32_t {
        x = std::clamp(x, 0, w - 1);
        y = std::clamp(y, 0, h - 1);
        return sp[static_cast<size_t>(y) * w + x];
    };

    // Seamless border reader: on opaque tiled gradients (like skies!), smoothly extrapolate
    // gentle border gradients instead of clamping into flat shelves that create sky stripes!
    auto at = [&](int x, int y) -> uint32_t {
        if (x >= 0 && x < w && y >= 0 && y < h) {
            return sp[static_cast<size_t>(y) * w + x];
        }
        int cx = std::clamp(x, 0, w - 1);
        int cy = std::clamp(y, 0, h - 1);
        uint32_t edge = sp[static_cast<size_t>(cy) * w + cx];
        if (is_cutout) return edge;
        int ix = std::clamp(cx - (x - cx), 0, w - 1);
        int iy = std::clamp(cy - (y - cy), 0, h - 1);
        uint32_t inner = sp[static_cast<size_t>(iy) * w + ix];
        int er = edge & 0xFF, eg = (edge >> 8) & 0xFF, eb = (edge >> 16) & 0xFF, ea = (edge >> 24) & 0xFF;
        int ir = inner & 0xFF, ig = (inner >> 8) & 0xFF, ib = (inner >> 16) & 0xFF;
        if (std::abs(er - ir) <= 28 && std::abs(eg - ig) <= 28 && std::abs(eb - ib) <= 28) {
            return pack_rgba(std::clamp(2 * er - ir, 0, 255),
                             std::clamp(2 * eg - ig, 0, 255),
                             std::clamp(2 * eb - ib, 0, 255), ea);
        }
        return edge;
    };

    // Resolve one subpixel corner of pixel E given:
    //   H = horizontal neighbor, V = vertical neighbor, D = diagonal neighbor,
    //   H2/V2 = extended neighbors along the 2:1 / 1:2 slope lines (xBR 5x5 neighborhood!)
    auto solve_corner = [](uint32_t E, uint32_t H, uint32_t V, uint32_t D,
                           uint32_t H_opp, uint32_t V_opp,
                           uint32_t H2, uint32_t V2) -> uint32_t {
        int wd_hv = yuv_dist(E, D) + yuv_dist(H_opp, V_opp) + yuv_dist(H, H2) + yuv_dist(V, V2);
        int wd_ed = yuv_dist(H, V) * 2 + yuv_dist(E, H_opp) + yuv_dist(E, V_opp);

        // Crisp 75% center-weighted baseline (12*E + 2*H + 2*V / 16):
        // Keeps menu track names & tiny text razor-sharp while keeping smooth gradients clean!
        int br = (12 * int(E & 0xFF) + 2 * int(H & 0xFF) + 2 * int(V & 0xFF) + 8) >> 4;
        int bg = (12 * int((E >> 8) & 0xFF) + 2 * int((H >> 8) & 0xFF) + 2 * int((V >> 8) & 0xFF) + 8) >> 4;
        int bb = (12 * int((E >> 16) & 0xFF) + 2 * int((H >> 16) & 0xFF) + 2 * int((V >> 16) & 0xFF) + 8) >> 4;
        int ba = (12 * int((E >> 24) & 0xFF) + 2 * int((H >> 24) & 0xFF) + 2 * int((V >> 24) & 0xFF) + 8) >> 4;
        uint32_t smooth_px = pack_rgba(br, bg, bb, ba);

        if (wd_ed + 32 < wd_hv) {
            int d_eh = yuv_dist(E, H);
            int d_ev = yuv_dist(E, V);
            uint32_t edge_col = lerp_rgba(H, V, 1, 2);
            bool steep_v = (yuv_dist(H, V2) * 2 < yuv_dist(V, H2));
            bool shallow_h = (yuv_dist(V, H2) * 2 < yuv_dist(H, V2));
            int blend_num = (steep_v || shallow_h) ? 11 : 9;
            int strength = std::clamp((wd_hv - wd_ed - 32) / 16, 1, 16);
            int w_num = (blend_num * strength) / 16;
            if (d_eh < d_ev && d_eh * 2 < d_ev) edge_col = H;
            else if (d_ev < d_eh && d_ev * 2 < d_eh) edge_col = V;
            return lerp_rgba(smooth_px, edge_col, w_num, 16);
        }
        return smooth_px;
    };
    (void)at_raw;

    for (int y = 0; y < h; ++y) {
        uint32_t* out0 = dp + static_cast<size_t>(y * 2) * dw;
        uint32_t* out1 = dp + static_cast<size_t>(y * 2 + 1) * dw;
        for (int x = 0; x < w; ++x) {
            uint32_t E  = at(x, y);
            uint32_t N  = at(x, y - 1);
            uint32_t S  = at(x, y + 1);
            uint32_t W  = at(x - 1, y);
            uint32_t Ea = at(x + 1, y);
            uint32_t NW = at(x - 1, y - 1);
            uint32_t NE = at(x + 1, y - 1);
            uint32_t SW = at(x - 1, y + 1);
            uint32_t SE = at(x + 1, y + 1);

            out0[x * 2]     = solve_corner(E, W,  N, NW, Ea, S,  at(x - 2, y), at(x, y - 2));
            out0[x * 2 + 1] = solve_corner(E, Ea, N, NE, W,  S,  at(x + 2, y), at(x, y - 2));
            out1[x * 2]     = solve_corner(E, W,  S, SW, Ea, N,  at(x - 2, y), at(x, y + 2));
            out1[x * 2 + 1] = solve_corner(E, Ea, S, SE, W,  N,  at(x + 2, y), at(x, y + 2));
        }
    }
}

// Single-pass Luma-only Contrast-Adaptive Clarity Enhancement.
// Keeps outermost 2-pixel border of opaque tiles untouched so tiled skies have ZERO seam stripes!
inline void apply_luma_clarity(std::vector<uint32_t>& px, int w, int h, float strength, bool is_cutout) {
    std::vector<uint32_t> out(px.size());
    const uint32_t* sp = px.data();
    uint32_t* dp = out.data();
    auto luma_of = [](uint32_t c) -> float {
        return 0.299f * float(c & 0xFF) + 0.587f * float((c >> 8) & 0xFF) + 0.114f * float((c >> 16) & 0xFF);
    };
    for (int y = 0; y < h; ++y) {
        const uint32_t* rm = sp + static_cast<size_t>(y > 0 ? y - 1 : 0) * w;
        const uint32_t* rc = sp + static_cast<size_t>(y) * w;
        const uint32_t* rp = sp + static_cast<size_t>(y + 1 < h ? y + 1 : h - 1) * w;
        uint32_t* ro = dp + static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            if (!is_cutout && (x < 2 || x >= w - 2 || y < 2 || y >= h - 2)) {
                ro[x] = rc[x];
                continue;
            }
            int xm = x > 0 ? x - 1 : 0;
            int xp = x + 1 < w ? x + 1 : w - 1;
            uint32_t c = rc[x];
            float y_c = luma_of(c);
            float y0 = luma_of(rm[x]);
            float y1 = luma_of(rp[x]);
            float y2 = luma_of(rc[xm]);
            float y3 = luma_of(rc[xp]);
            float mn = std::min({y_c, y0, y1, y2, y3});
            float mx = std::max({y_c, y0, y1, y2, y3});
            float avg = (y0 + y1 + y2 + y3) * 0.25f;
            float amp = std::sqrt(std::clamp(std::min(mn, 255.0f - mx) / std::max(mx, 1.0f), 0.0f, 1.0f));
            float delta = (y_c - avg) * strength * (0.45f + 0.55f * amp);
            delta = std::clamp(delta, -22.0f, 22.0f);
            int r = std::clamp(int(float(c & 0xFF) + delta + 0.5f), 0, 255);
            int g = std::clamp(int(float((c >> 8) & 0xFF) + delta + 0.5f), 0, 255);
            int b = std::clamp(int(float((c >> 16) & 0xFF) + delta + 0.5f), 0, 255);
            int a = (c >> 24) & 0xFF;
            ro[x] = pack_rgba(r, g, b, a);
        }
    }
    px.swap(out);
}

struct TexCache {
    std::unordered_map<uint64_t, CachedTex> map;
    std::unordered_set<uint64_t> dumped;
    AsyncDumpWorker dump_worker;
    int cached_detail = -1;
    bool cached_hd_packs = true;
    uint32_t tex_gen = 1;

    std::mutex upload_mtx;
    std::vector<PendingTexUpload> pending_uploads;

    static inline uint64_t fnv_mix(uint64_t h, uint64_t v) {
        return (h ^ v) * 1099511628211ull;
    }

    void drain_uploads(std::vector<PendingTexUpload>& out) {
        std::lock_guard<std::mutex> lk(upload_mtx);
        out.swap(pending_uploads);
    }

    template <typename TileT, typename SampleFn>
    const CachedTex& fetch(const TileT& tile, int w, int h,
                           const uint8_t* tmem, const uint16_t* tlut, bool tlut_loaded,
                           const qol::Settings& s, SampleFn&& sample_native) {
        if (cached_detail != s.tex_detail || cached_hd_packs != s.hd_textures) {
            map.clear();
            cached_detail = s.tex_detail;
            cached_hd_packs = s.hd_textures;
            ++tex_gen;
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

        uint64_t content_hash = 14695981039346656037ull;
        content_hash = fnv_mix(content_hash, (uint64_t(tile.fmt) << 24) | (uint64_t(tile.siz) << 16) | (uint64_t(w) << 8) | uint64_t(h));
        content_hash = fnv_mix(content_hash, (uint64_t(tile.pal) << 24) | (uint64_t(tlut_loaded ? 1 : 0) << 20) | uint64_t(row_bytes));
        content_hash = fnv_mix(content_hash, (uint64_t(tile.cms) << 24) | (uint64_t(tile.cmt) << 16) | (uint64_t(tile.masks) << 8) | uint64_t(tile.maskt));

        uint32_t i = 0;
        for (; i + 4 <= span; i += 4) {
            uint32_t idx = (base_bytes + i) & 0xFFFu;
            uint32_t word = 0;
            if (idx + 4 <= 4096u) {
                std::memcpy(&word, tmem + idx, 4);
            } else {
                word = uint32_t(tmem[idx])
                     | (uint32_t(tmem[(idx + 1) & 0xFFFu]) << 8)
                     | (uint32_t(tmem[(idx + 2) & 0xFFFu]) << 16)
                     | (uint32_t(tmem[(idx + 3) & 0xFFFu]) << 24);
            }
            content_hash = fnv_mix(content_hash, word);
        }
        for (; i < span; ++i) {
            content_hash = fnv_mix(content_hash, tmem[(base_bytes + i) & 0xFFFu]);
        }
        if (tile.fmt == 2 && tlut_loaded) {
            int p_off = (tile.siz == 0) ? ((tile.pal * 16) & 0xFF) : 0;
            int p_cnt = (tile.siz == 0) ? 16 : 256;
            for (int pi = 0; pi < p_cnt; pi += 2) {
                uint32_t pair = uint32_t(tlut[(p_off + pi) & 0xFF]) | (uint32_t(tlut[(p_off + pi + 1) & 0xFF]) << 16);
                content_hash = fnv_mix(content_hash, pair);
            }
        }
        if (content_hash == 0) content_hash = 1;

        uint64_t gpu_key = fnv_mix(content_hash, uint64_t(tex_gen) * 0x9E3779B97F4A7C15ull);
        if (gpu_key == 0) gpu_key = 1;

        auto it = map.find(gpu_key);
        if (it != map.end()) {
            return it->second;
        }

        std::vector<uint32_t> native(static_cast<size_t>(w) * h);
        bool has_trans = false, has_opaque = false, has_mid = false;
        for (int v = 0; v < h; ++v) {
            for (int u = 0; u < w; ++u) {
                uint8_t r = 0, g = 0, b = 0, a = 255;
                sample_native(u, v, r, g, b, a);
                if (a <= 16) has_trans = true;
                else if (a >= 240) has_opaque = true;
                else has_mid = true;
                native[static_cast<size_t>(v) * w + u] = pack_rgba(r, g, b, a);
            }
        }
        const bool is_cutout = has_trans && has_opaque && !has_mid;

        // Async background BMP dump (original untouched native pixels)
        if (s.dump_textures && dumped.insert(content_hash).second) {
            char name[96];
            std::snprintf(name, sizeof(name), "textures_dump/%016llx_%dx%d.bmp",
                          static_cast<unsigned long long>(content_hash), w, h);
            dump_worker.enqueue(std::string(name), w, h, native);
        }

        if (has_trans && has_opaque) {
            bleed_transparent_rgb(native, w, h);
        }

        CachedTex entry;
        entry.hash = gpu_key;
        entry.is_cutout = is_cutout;
        bool loaded_ext = false;
        if (s.hd_textures) {
            char name[96];
            std::snprintf(name, sizeof(name), "textures/%016llx.bmp", static_cast<unsigned long long>(content_hash));
            loaded_ext = load_bmp_rgba(name, entry);
            if (loaded_ext) {
                entry.scale = std::max(1, entry.w / std::max(1, w));
            }
        }

        if (!loaded_ext) {
            if (s.tex_detail == qol::DETAIL_ARCADE_HD && w >= 4 && h >= 4 && w <= 256 && h <= 256) {
                // Only de-band opaque smooth gradients (never soften 1-bit cutout text/labels!)
                if (!is_cutout) deband_5bit_gentle(native, w, h);
                std::vector<uint32_t> up2;
                upscale_directional_2x(native, w, h, is_cutout, up2);
                if (w <= 64 && h <= 64) {
                    upscale_directional_2x(up2, w * 2, h * 2, is_cutout, entry.pixels);
                    apply_luma_clarity(entry.pixels, w * 4, h * 4, is_cutout ? 0.60f : 0.35f, is_cutout);
                    entry.w = w * 4;
                    entry.h = h * 4;
                    entry.scale = 4;
                } else {
                    apply_luma_clarity(up2, w * 2, h * 2, is_cutout ? 0.45f : 0.25f, is_cutout);
                    entry.w = w * 2;
                    entry.h = h * 2;
                    entry.scale = 2;
                    entry.pixels = std::move(up2);
                }
            } else if (s.tex_detail == qol::DETAIL_CRISP && w >= 4 && h >= 4 && w <= 256 && h <= 256) {
                upscale_directional_2x(native, w, h, is_cutout, entry.pixels);
                apply_luma_clarity(entry.pixels, w * 2, h * 2, is_cutout ? 0.40f : 0.25f, is_cutout);
                entry.w = w * 2;
                entry.h = h * 2;
                entry.scale = 2;
            } else {
                entry.w = w;
                entry.h = h;
                entry.scale = 1;
                entry.pixels = std::move(native);
            }
        }

        {
            std::lock_guard<std::mutex> lk(upload_mtx);
            pending_uploads.push_back(PendingTexUpload{gpu_key, tex_gen, entry.w, entry.h, entry.pixels});
        }

        auto [ins_it, _] = map.emplace(gpu_key, std::move(entry));
        return ins_it->second;
    }
};

inline TexCache g_tex_cache{};

}  // namespace hd
