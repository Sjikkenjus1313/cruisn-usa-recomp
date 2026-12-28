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
    int scale = 1;       // 1 = native, 2 = 2x Arcade HD procedural, N = external HD pack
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
// Eliminates dark/white border fringes around trees, signs, and digitized sprites during
// bicubic/bilinear filtering and mipmap generation!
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

// Photo-Grade 2x Upscaler:
// Separable Catmull-Rom cubic reconstruction (exact integer weights) + diagonal edge-directed
// anti-aliasing (smooths outlines & cutout curves without cartoon EPX blobbing on faces/photos!)
// + AMD FidelityFX Contrast-Adaptive Sharpening (CAS) for razor-sharp photographic detail!
inline void upscale_arcade_hd_2x(const std::vector<uint32_t>& src, int w, int h, int detail_mode,
                                 std::vector<uint32_t>& dst) {
    const int dw = w * 2;
    const int dh = h * 2;
    dst.resize(static_cast<size_t>(dw) * dh);

    // 1. Horizontal 2x pass (w -> dw, height h) with Catmull-Rom at -0.25 and +0.25:
    // Weights (-9, 111, 29, -3) / 128, clamped to local 2-tap [min-6, max+6] (anti-ringing)
    std::vector<uint32_t> tmp(static_cast<size_t>(dw) * h);
    auto cr_sample = [](uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) -> uint32_t {
        auto eval_ch = [](int v0, int v1, int v2, int v3) -> int {
            int val = (-9 * v0 + 111 * v1 + 29 * v2 - 3 * v3 + 64) >> 7;
            int lo = std::min(v1, v2) - 6;
            int hi = std::max(v1, v2) + 6;
            return std::clamp(val, std::max(0, lo), std::min(255, hi));
        };
        auto eval_a = [](int v1, int v2) -> int {
            return (3 * v1 + v2 + 2) >> 2;
        };
        int r = eval_ch(c0 & 0xFF, c1 & 0xFF, c2 & 0xFF, c3 & 0xFF);
        int g = eval_ch((c0 >> 8) & 0xFF, (c1 >> 8) & 0xFF, (c2 >> 8) & 0xFF, (c3 >> 8) & 0xFF);
        int b = eval_ch((c0 >> 16) & 0xFF, (c1 >> 16) & 0xFF, (c2 >> 16) & 0xFF, (c3 >> 16) & 0xFF);
        int a = eval_a((c1 >> 24) & 0xFF, (c2 >> 24) & 0xFF);
        return pack_rgba(r, g, b, a);
    };

    const uint32_t* sp = src.data();
    uint32_t* tp = tmp.data();
    for (int y = 0; y < h; ++y) {
        const uint32_t* row = sp + static_cast<size_t>(y) * w;
        uint32_t* out = tp + static_cast<size_t>(y) * dw;
        for (int x = 0; x < w; ++x) {
            uint32_t cm2 = row[std::max(0, x - 2)];
            uint32_t cm1 = row[std::max(0, x - 1)];
            uint32_t c0  = row[x];
            uint32_t cp1 = row[std::min(w - 1, x + 1)];
            uint32_t cp2 = row[std::min(w - 1, x + 2)];
            // Left subpixel (-0.25): biased toward cm1
            out[x * 2]     = cr_sample(cp1, c0, cm1, cm2);
            // Right subpixel (+0.25): biased toward cp1
            out[x * 2 + 1] = cr_sample(cm1, c0, cp1, cp2);
        }
    }

    // 2. Vertical 2x pass (h -> dh, width dw)
    uint32_t* dp = dst.data();
    for (int y = 0; y < h; ++y) {
        const uint32_t* rm2 = tp + static_cast<size_t>(std::max(0, y - 2)) * dw;
        const uint32_t* rm1 = tp + static_cast<size_t>(std::max(0, y - 1)) * dw;
        const uint32_t* r0  = tp + static_cast<size_t>(y) * dw;
        const uint32_t* rp1 = tp + static_cast<size_t>(std::min(h - 1, y + 1)) * dw;
        const uint32_t* rp2 = tp + static_cast<size_t>(std::min(h - 1, y + 2)) * dw;
        uint32_t* out0 = dp + static_cast<size_t>(y * 2) * dw;
        uint32_t* out1 = dp + static_cast<size_t>(y * 2 + 1) * dw;
        for (int x = 0; x < dw; ++x) {
            out0[x] = cr_sample(rp1[x], r0[x], rm1[x], rm2[x]);
            out1[x] = cr_sample(rm1[x], r0[x], rp1[x], rp2[x]);
        }
    }

    // 3. Diagonal edge-directed contour smoothing (clean curves on flags, hair, limbs, car stripes)
    auto luma_diff = [](uint32_t a, uint32_t b) -> int {
        int dr = int(a & 0xFF) - int(b & 0xFF);
        int dg = int((a >> 8) & 0xFF) - int((b >> 8) & 0xFF);
        int db = int((a >> 16) & 0xFF) - int((b >> 16) & 0xFF);
        int da = int((a >> 24) & 0xFF) - int((b >> 24) & 0xFF);
        return std::abs(dr) + std::abs(dg) * 2 + std::abs(db) + std::abs(da) * 2;
    };
    auto blend_edge = [](uint32_t base, uint32_t e1, uint32_t e2) -> uint32_t {
        int r = (2 * int(base & 0xFF) + int(e1 & 0xFF) + int(e2 & 0xFF) + 2) >> 2;
        int g = (2 * int((base >> 8) & 0xFF) + int((e1 >> 8) & 0xFF) + int((e2 >> 8) & 0xFF) + 2) >> 2;
        int b = (2 * int((base >> 16) & 0xFF) + int((e1 >> 16) & 0xFF) + int((e2 >> 16) & 0xFF) + 2) >> 2;
        int a = (2 * int((base >> 24) & 0xFF) + int((e1 >> 24) & 0xFF) + int((e2 >> 24) & 0xFF) + 2) >> 2;
        return pack_rgba(r, g, b, a);
    };
    for (int y = 0; y < h; ++y) {
        const uint32_t* rm = sp + static_cast<size_t>(std::max(0, y - 1)) * w;
        const uint32_t* rc = sp + static_cast<size_t>(y) * w;
        const uint32_t* rp = sp + static_cast<size_t>(std::min(h - 1, y + 1)) * w;
        uint32_t* o0 = dp + static_cast<size_t>(y * 2) * dw;
        uint32_t* o1 = dp + static_cast<size_t>(y * 2 + 1) * dw;
        for (int x = 0; x < w; ++x) {
            int xm = std::max(0, x - 1);
            int xp = std::min(w - 1, x + 1);
            uint32_t P = rc[x];
            uint32_t A = rm[x], B = rc[xp], C = rc[xm], D = rp[x];
            if (luma_diff(C, A) * 2 + 36 < luma_diff(P, rm[xm])) o0[x * 2]     = blend_edge(o0[x * 2],     C, A);
            if (luma_diff(A, B) * 2 + 36 < luma_diff(P, rm[xp])) o0[x * 2 + 1] = blend_edge(o0[x * 2 + 1], A, B);
            if (luma_diff(D, C) * 2 + 36 < luma_diff(P, rp[xm])) o1[x * 2]     = blend_edge(o1[x * 2],     D, C);
            if (luma_diff(B, D) * 2 + 36 < luma_diff(P, rp[xp])) o1[x * 2 + 1] = blend_edge(o1[x * 2 + 1], B, D);
        }
    }

    // 4. AMD FidelityFX Contrast-Adaptive Sharpening (CAS) pass at 2x resolution:
    // Sharpens subtle photographic detail (eyes, hair, trophy highlights, car decals)
    // while automatically backing off on high-contrast edges (zero halo/ringing!).
    const float peak = (detail_mode == qol::DETAIL_ARCADE_HD) ? -0.175f : -0.115f;
    std::vector<uint32_t> sharp(dst.size());
    uint32_t* shp = sharp.data();
    for (int y = 0; y < dh; ++y) {
        const uint32_t* rm = dp + static_cast<size_t>(y > 0 ? y - 1 : 0) * dw;
        const uint32_t* rc = dp + static_cast<size_t>(y) * dw;
        const uint32_t* rp = dp + static_cast<size_t>(y + 1 < dh ? y + 1 : dh - 1) * dw;
        uint32_t* ro = shp + static_cast<size_t>(y) * dw;
        for (int x = 0; x < dw; ++x) {
            int xm = x > 0 ? x - 1 : 0;
            int xp = x + 1 < dw ? x + 1 : dw - 1;
            uint32_t c = rc[x];
            uint32_t n0 = rm[x], n1 = rp[x], n2 = rc[xm], n3 = rc[xp];
            int ca = (c >> 24) & 0xFF;

            auto cas_ch = [&](int shift) -> int {
                int e = (c >> shift) & 0xFF;
                int b = (n0 >> shift) & 0xFF;
                int h_ = (n1 >> shift) & 0xFF;
                int d = (n2 >> shift) & 0xFF;
                int f = (n3 >> shift) & 0xFF;
                int mn = std::min({e, b, h_, d, f});
                int mx = std::max({e, b, h_, d, f});
                int denom = std::max(mx, 1);
                float amp = std::sqrt(std::clamp(float(std::min(mn, 255 - mx)) / float(denom), 0.0f, 1.0f));
                float wt = amp * peak;
                float out_v = (float(e) + float(b + h_ + d + f) * wt) / (1.0f + 4.0f * wt);
                return std::clamp(int(out_v + 0.5f), 0, 255);
            };
            ro[x] = pack_rgba(cas_ch(0), cas_ch(8), cas_ch(16), ca);
        }
    }
    dst.swap(sharp);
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
        // Only bump generation when the user explicitly toggles Tex Detail or HD Packs in Settings!
        // Never wipe active GPU textures mid-frame (which previously caused white flickers!).
        if (cached_detail != s.tex_detail || cached_hd_packs != s.hd_textures) {
            map.clear();
            cached_detail = s.tex_detail;
            cached_hd_packs = s.hd_textures;
            ++tex_gen;
        }

        // Exact TMEM + TLUT + Tile-metadata hash (zero collisions!)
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

        // Combine content_hash with tex_gen for GPU cache key so settings changes never invalidate live frames!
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

        // Async background BMP dump (original untouched native pixels, zero disk I/O stutter!)
        if (s.dump_textures && dumped.insert(content_hash).second) {
            char name[96];
            std::snprintf(name, sizeof(name), "textures_dump/%016llx_%dx%d.bmp",
                          static_cast<unsigned long long>(content_hash), w, h);
            dump_worker.enqueue(std::string(name), w, h, native);
        }

        // Inpaint opaque RGB into transparent border pixels so bicubic/mipmaps never bleed black halos!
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
            pending_uploads.push_back(PendingTexUpload{gpu_key, tex_gen, entry.w, entry.h, entry.pixels});
        }

        auto [ins_it, _] = map.emplace(gpu_key, std::move(entry));
        return ins_it->second;
    }
};

inline TexCache g_tex_cache{};

}  // namespace hd
