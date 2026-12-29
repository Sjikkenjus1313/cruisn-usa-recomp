// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "qol_settings.hpp"
#include "hd_graphics.hpp"
#include "ui_font_sdf.hpp"
#include "about_showcase_art.hpp"
#include "cruisn_icon_rgba.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#ifndef GL_DEPTH_CLAMP
#define GL_DEPTH_CLAMP 0x864F
#endif
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif
#ifndef GL_MAX_SAMPLES
#define GL_MAX_SAMPLES 0x8D57
#endif

namespace glr {

// ============================================================================
// Dynamic OpenGL 3.3 Core function pointers (loaded via SDL_GL_GetProcAddress)
// ============================================================================
namespace fn {
inline PFNGLCREATESHADERPROC CreateShader = nullptr;
inline PFNGLSHADERSOURCEPROC ShaderSource = nullptr;
inline PFNGLCOMPILESHADERPROC CompileShader = nullptr;
inline PFNGLGETSHADERIVPROC GetShaderiv = nullptr;
inline PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog = nullptr;
inline PFNGLDELETESHADERPROC DeleteShader = nullptr;
inline PFNGLCREATEPROGRAMPROC CreateProgram = nullptr;
inline PFNGLATTACHSHADERPROC AttachShader = nullptr;
inline PFNGLLINKPROGRAMPROC LinkProgram = nullptr;
inline PFNGLGETPROGRAMIVPROC GetProgramiv = nullptr;
inline PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog = nullptr;
inline PFNGLUSEPROGRAMPROC UseProgram = nullptr;
inline PFNGLDELETEPROGRAMPROC DeleteProgram = nullptr;
inline PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation = nullptr;
inline PFNGLUNIFORM1IPROC Uniform1i = nullptr;
inline PFNGLUNIFORM1FPROC Uniform1f = nullptr;
inline PFNGLUNIFORM2FPROC Uniform2f = nullptr;
inline PFNGLUNIFORM4FPROC Uniform4f = nullptr;
inline PFNGLUNIFORM4IPROC Uniform4i = nullptr;
inline PFNGLUNIFORMMATRIX4FVPROC UniformMatrix4fv = nullptr;
inline PFNGLGENVERTEXARRAYSPROC GenVertexArrays = nullptr;
inline PFNGLBINDVERTEXARRAYPROC BindVertexArray = nullptr;
inline PFNGLDELETEVERTEXARRAYSPROC DeleteVertexArrays = nullptr;
inline PFNGLGENBUFFERSPROC GenBuffers = nullptr;
inline PFNGLBINDBUFFERPROC BindBuffer = nullptr;
inline PFNGLBUFFERDATAPROC BufferData = nullptr;
inline PFNGLBUFFERSUBDATAPROC BufferSubData = nullptr;
inline PFNGLDELETEBUFFERSPROC DeleteBuffers = nullptr;
inline PFNGLENABLEVERTEXATTRIBARRAYPROC EnableVertexAttribArray = nullptr;
inline PFNGLVERTEXATTRIBPOINTERPROC VertexAttribPointer = nullptr;
inline PFNGLACTIVETEXTUREPROC ActiveTexture = nullptr;
inline PFNGLGENERATEMIPMAPPROC GenerateMipmap = nullptr;
inline PFNGLGENFRAMEBUFFERSPROC GenFramebuffers = nullptr;
inline PFNGLBINDFRAMEBUFFERPROC BindFramebuffer = nullptr;
inline PFNGLFRAMEBUFFERTEXTURE2DPROC FramebufferTexture2D = nullptr;
inline PFNGLFRAMEBUFFERRENDERBUFFERPROC FramebufferRenderbuffer = nullptr;
inline PFNGLCHECKFRAMEBUFFERSTATUSPROC CheckFramebufferStatus = nullptr;
inline PFNGLDELETEFRAMEBUFFERSPROC DeleteFramebuffers = nullptr;
inline PFNGLGENRENDERBUFFERSPROC GenRenderbuffers = nullptr;
inline PFNGLBINDRENDERBUFFERPROC BindRenderbuffer = nullptr;
inline PFNGLRENDERBUFFERSTORAGEPROC RenderbufferStorage = nullptr;
inline PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC RenderbufferStorageMultisample = nullptr;
inline PFNGLDELETERENDERBUFFERSPROC DeleteRenderbuffers = nullptr;
inline PFNGLBLITFRAMEBUFFERPROC BlitFramebuffer = nullptr;

template <typename T>
inline bool load_one(T& out, const char* name) {
    out = reinterpret_cast<T>(SDL_GL_GetProcAddress(name));
    return out != nullptr;
}

inline bool load_all() {
    bool ok = true;
    ok &= load_one(CreateShader, "glCreateShader");
    ok &= load_one(ShaderSource, "glShaderSource");
    ok &= load_one(CompileShader, "glCompileShader");
    ok &= load_one(GetShaderiv, "glGetShaderiv");
    ok &= load_one(GetShaderInfoLog, "glGetShaderInfoLog");
    ok &= load_one(DeleteShader, "glDeleteShader");
    ok &= load_one(CreateProgram, "glCreateProgram");
    ok &= load_one(AttachShader, "glAttachShader");
    ok &= load_one(LinkProgram, "glLinkProgram");
    ok &= load_one(GetProgramiv, "glGetProgramiv");
    ok &= load_one(GetProgramInfoLog, "glGetProgramInfoLog");
    ok &= load_one(UseProgram, "glUseProgram");
    ok &= load_one(DeleteProgram, "glDeleteProgram");
    ok &= load_one(GetUniformLocation, "glGetUniformLocation");
    ok &= load_one(Uniform1i, "glUniform1i");
    ok &= load_one(Uniform1f, "glUniform1f");
    ok &= load_one(Uniform2f, "glUniform2f");
    ok &= load_one(Uniform4f, "glUniform4f");
    ok &= load_one(Uniform4i, "glUniform4i");
    ok &= load_one(UniformMatrix4fv, "glUniformMatrix4fv");
    ok &= load_one(GenVertexArrays, "glGenVertexArrays");
    ok &= load_one(BindVertexArray, "glBindVertexArray");
    ok &= load_one(DeleteVertexArrays, "glDeleteVertexArrays");
    ok &= load_one(GenBuffers, "glGenBuffers");
    ok &= load_one(BindBuffer, "glBindBuffer");
    ok &= load_one(BufferData, "glBufferData");
    ok &= load_one(BufferSubData, "glBufferSubData");
    ok &= load_one(DeleteBuffers, "glDeleteBuffers");
    ok &= load_one(EnableVertexAttribArray, "glEnableVertexAttribArray");
    ok &= load_one(VertexAttribPointer, "glVertexAttribPointer");
    ok &= load_one(ActiveTexture, "glActiveTexture");
    load_one(GenerateMipmap, "glGenerateMipmap");
    ok &= load_one(GenFramebuffers, "glGenFramebuffers");
    ok &= load_one(BindFramebuffer, "glBindFramebuffer");
    ok &= load_one(FramebufferTexture2D, "glFramebufferTexture2D");
    ok &= load_one(FramebufferRenderbuffer, "glFramebufferRenderbuffer");
    ok &= load_one(CheckFramebufferStatus, "glCheckFramebufferStatus");
    ok &= load_one(DeleteFramebuffers, "glDeleteFramebuffers");
    ok &= load_one(GenRenderbuffers, "glGenRenderbuffers");
    ok &= load_one(BindRenderbuffer, "glBindRenderbuffer");
    ok &= load_one(RenderbufferStorage, "glRenderbufferStorage");
    load_one(RenderbufferStorageMultisample, "glRenderbufferStorageMultisample");
    ok &= load_one(DeleteRenderbuffers, "glDeleteRenderbuffers");
    ok &= load_one(BlitFramebuffer, "glBlitFramebuffer");
    return ok;
}
}  // namespace fn

// ============================================================================
// GPU Scene Command Stream (built on EmuThread in <0.3ms, rendered on GPU!)
// ============================================================================
enum SpaceMode : uint8_t {
    SPACE_3D_PERSP = 0,  // True 16:9 expanded horizontal FOV (zero stretch)
    SPACE_2D_FILL  = 1,  // Full-width sky, horizon, fade, or menu backdrop (zero black bars!)
    SPACE_2D_HUD   = 2,  // Crisp unstretched HUD overlay drawn over 3D
};

struct GlVertex {
    float x, y, z, w;
    float u, v;
    float r, g, b, a;
};

struct MvpEntry {
    float model[16];     // Row-major 4x4 camera-space ModelView matrix
    float proj[16];      // Row-major 4x4 Projection matrix
    float mvp[16];       // Row-major 4x4 model * proj
    float prev_model[16];
    float prev_proj[16];
    uint64_t vtx_key = 0;   // Slot-invariant vertex buffer key (static addr OR geometry hash)
    uint64_t tex_hash = 0;  // First texture drawn with this MVP (prevents cross-object matching!)
    float cam_x = 0.0f, cam_y = 0.0f, cam_z = 0.0f;  // True 3D camera-space centroid of vertices
    float mean_w = 0.0f;                              // Mean clip W (true distance from camera)
    float prev_fade = 1.0f;  // Smooth temporal horizon fade-in (previous N64 frame)
    float fade = 1.0f;       // Smooth temporal horizon fade-in (current N64 frame)
    bool is_perspective = false;
    float vp_tx = 160.0f, vp_ty = 120.0f, vp_sx = 160.0f, vp_sy = 120.0f;
    float fog_mul = 0.0f, fog_off = 0.0f;
    bool fog_vtx = false;
    bool has_interp = false;
};

struct DrawCmd {
    uint32_t first_vtx = 0;
    uint32_t vtx_count = 0;
    int32_t mvp_idx = -1;     // >=0: object-space + MVP; -2: pre-transformed 4D clip-space; -1: 2D screen-space
    uint8_t space_mode = SPACE_2D_FILL;
    uint64_t tex_hash = 0;
    int tex_w = 0, tex_h = 0, tex_scale = 1;
    uint8_t cms = 0, cmt = 0, masks = 0, maskt = 0;
    int sc_ulx = 0, sc_uly = 0, sc_lrx = 320, sc_lry = 240;
    float vp_tx = 160.0f, vp_ty = 120.0f, vp_sx = 160.0f, vp_sy = 120.0f;

    uint8_t cc_a0 = 0, cc_b0 = 0, cc_c0 = 0, cc_d0 = 0;
    uint8_t cc_Aa0 = 0, cc_Ab0 = 0, cc_Ac0 = 0, cc_Ad0 = 0;
    uint8_t cc_a1 = 0, cc_b1 = 0, cc_c1 = 0, cc_d1 = 0;
    uint8_t cc_Aa1 = 0, cc_Ab1 = 0, cc_Ac1 = 0, cc_Ad1 = 0;

    float prim[4] = {1, 1, 1, 1};
    float env[4] = {1, 1, 1, 1};
    float fog[4] = {0.7f, 0.55f, 0.47f, 1.0f};

    uint8_t two_cycle = 0, copy_mode = 0, fog_enabled = 0, use_tex = 0;
    uint8_t z_cmp = 0, z_upd = 0, zmode = 0, cull_mode = 0;
    uint8_t alpha_cutout = 0, alpha_cvg_sel = 0, cvg_x_alpha = 0, is_xlu_blend = 0;
    uint8_t is_fillrect = 0;
    uint8_t is_texrect = 0;
    uint8_t is_cutout = 0;

    bool can_merge(const DrawCmd& o) const {
        if (mvp_idx != o.mvp_idx || space_mode != o.space_mode || tex_hash != o.tex_hash) return false;
        if (is_fillrect != o.is_fillrect || is_texrect != o.is_texrect || is_cutout != o.is_cutout) return false;
        if (sc_ulx != o.sc_ulx || sc_uly != o.sc_uly || sc_lrx != o.sc_lrx || sc_lry != o.sc_lry) return false;
        if (cms != o.cms || cmt != o.cmt || masks != o.masks || maskt != o.maskt) return false;
        if (two_cycle != o.two_cycle || copy_mode != o.copy_mode || fog_enabled != o.fog_enabled || use_tex != o.use_tex) return false;
        if (z_cmp != o.z_cmp || z_upd != o.z_upd || zmode != o.zmode || cull_mode != o.cull_mode) return false;
        if (alpha_cutout != o.alpha_cutout || alpha_cvg_sel != o.alpha_cvg_sel || cvg_x_alpha != o.cvg_x_alpha || is_xlu_blend != o.is_xlu_blend) return false;
        if (cc_a0 != o.cc_a0 || cc_b0 != o.cc_b0 || cc_c0 != o.cc_c0 || cc_d0 != o.cc_d0) return false;
        if (cc_Aa0 != o.cc_Aa0 || cc_Ab0 != o.cc_Ab0 || cc_Ac0 != o.cc_Ac0 || cc_Ad0 != o.cc_Ad0) return false;
        if (two_cycle && (cc_a1 != o.cc_a1 || cc_b1 != o.cc_b1 || cc_c1 != o.cc_c1 || cc_d1 != o.cc_d1 ||
                          cc_Aa1 != o.cc_Aa1 || cc_Ab1 != o.cc_Ab1 || cc_Ac1 != o.cc_Ac1 || cc_Ad1 != o.cc_Ad1)) return false;
        if (std::memcmp(prim, o.prim, sizeof(prim)) != 0 ||
            std::memcmp(env, o.env, sizeof(env)) != 0 ||
            std::memcmp(fog, o.fog, sizeof(fog)) != 0) return false;
        return true;
    }
};

struct SceneFrame {
    bool is_legacy = false;
    bool is_racing = false;
    bool interp_ready = false;
    uint32_t overlay_seg = 3;
    uint32_t tex_gen = 1;
    std::vector<GlVertex> verts;
    std::vector<MvpEntry> mvps;
    std::vector<DrawCmd> cmds;
    std::vector<uint32_t> legacy_rgba;

    void clear_scene(uint32_t seg, uint32_t gen) {
        is_legacy = false;
        is_racing = (seg == 2);
        interp_ready = false;
        overlay_seg = seg;
        tex_gen = gen;
        verts.clear();
        mvps.clear();
        cmds.clear();
    }

    int32_t push_mvp(const MvpEntry& e) {
        int32_t idx = static_cast<int32_t>(mvps.size());
        mvps.push_back(e);
        return idx;
    }

    void push_tri(const DrawCmd& proto, const GlVertex& v0, const GlVertex& v1, const GlVertex& v2) {
        uint32_t start = static_cast<uint32_t>(verts.size());
        verts.push_back(v0);
        verts.push_back(v1);
        verts.push_back(v2);
        if (!cmds.empty() && cmds.back().can_merge(proto) && cmds.back().first_vtx + cmds.back().vtx_count == start) {
            cmds.back().vtx_count += 3;
        } else {
            DrawCmd c = proto;
            c.first_vtx = start;
            c.vtx_count = 3;
            cmds.push_back(c);
        }
    }

    void push_quad(const DrawCmd& proto, const GlVertex& v0, const GlVertex& v1, const GlVertex& v2, const GlVertex& v3) {
        push_tri(proto, v0, v1, v2);
        push_tri(proto, v0, v2, v3);
    }
};

// ============================================================================
// Zero-Copy Frame Bridge + Multi-Pass Global Best-Pair 60 FPS Matcher
// ============================================================================
struct FrameBridge {
    using Clock = std::chrono::steady_clock;

    std::shared_ptr<SceneFrame> working = std::make_shared<SceneFrame>();
    bool drew_this_frame = false;
    bool frame_has_3d_persp = false;

    std::vector<MvpEntry> prev_mvps;
    uint32_t prev_overlay_seg = 3;

    std::mutex mtx;
    std::shared_ptr<const SceneFrame> published;
    uint64_t serial = 0;

    std::atomic<bool> pause_snap_wanted{false};
    std::mutex snap_mtx;
    std::vector<uint16_t> snap_5551;
    bool snap_valid = false;

    void begin_dl(uint32_t overlay_seg) {
        if (!working || working.use_count() > 1) {
            working = std::make_shared<SceneFrame>();
        }
        working->clear_scene(overlay_seg, hd::g_tex_cache.tex_gen);
        drew_this_frame = true;
        frame_has_3d_persp = false;
    }

    static inline void mul4x4(float out[16], const float a[16], const float b[16]) {
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                out[r * 4 + c] = a[r * 4 + 0] * b[0 * 4 + c]
                               + a[r * 4 + 1] * b[1 * 4 + c]
                               + a[r * 4 + 2] * b[2 * 4 + c]
                               + a[r * 4 + 3] * b[3 * 4 + c];
            }
        }
    }

    // Physics-accurate camera-space continuity check using TRUE vertex centroid (cam_x, cam_y, cam_z).
    static float camera_space_cost(const MvpEntry& prev, const MvpEntry& curr, bool require_same_tex, float tight_scale) {
        if (require_same_tex && prev.tex_hash != curr.tex_hash) return 1e9f;

        float max_rot_diff = 0.0f;
        float basis_scale = 0.001f;
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                float p = prev.model[r * 4 + c];
                float m = curr.model[r * 4 + c];
                basis_scale = std::max(basis_scale, std::fabs(m));
                max_rot_diff = std::max(max_rot_diff, std::fabs(p - m));
            }
        }
        if (max_rot_diff > basis_scale * 0.25f) return 1e9f;

        for (int i = 0; i < 16; ++i) {
            if (std::fabs(prev.proj[i] - curr.proj[i]) > std::max(0.25f, std::fabs(curr.proj[i]) * 0.18f)) {
                return 1e9f;
            }
        }

        float px = prev.cam_x, py = prev.cam_y, pz = prev.cam_z;
        float cx = curr.cam_x, cy = curr.cam_y, cz = curr.cam_z;

        // NEVER match objects on opposite sides of the road!
        if (std::fabs(px) > 300.0f && std::fabs(cx) > 300.0f && (px * cx) < 0.0f) return 1e9f;

        float dx = std::fabs(cx - px);
        float dy = std::fabs(cy - py);
        float dz = std::fabs(cz - pz);

        float dist = std::max(1500.0f, std::fabs(cz));
        float max_dx = (1200.0f + dist * 0.28f) * tight_scale;
        float max_dy = (1000.0f + dist * 0.25f) * tight_scale;
        float max_dz = (6500.0f + (std::fabs(cx) + std::fabs(cy)) * 0.28f) * tight_scale;
        if (dx > max_dx || dy > max_dy || dz > max_dz) return 1e9f;

        return (dx / max_dx) * 1.5f + (dy / max_dy) * 1.5f + (dz / max_dz) * 1.0f
             + (max_rot_diff / basis_scale) * 2.0f;
    }

    void match_mvps_for_interp() {
        auto& mvps = working->mvps;
        working->interp_ready = false;
        for (auto& m : mvps) {
            std::memcpy(m.prev_model, m.model, sizeof(m.model));
            std::memcpy(m.prev_proj, m.proj, sizeof(m.proj));
            m.has_interp = false;
            m.prev_fade = 1.0f;
            m.fade = 1.0f;
        }
        if (working->overlay_seg != prev_overlay_seg || !working->is_racing || prev_mvps.empty()) {
            return;
        }

        struct PairCand { float cost; size_t pi; size_t ci; };
        std::vector<PairCand> pairs;
        std::vector<uint8_t> used_prev(prev_mvps.size(), 0);
        std::vector<uint8_t> used_curr(mvps.size(), 0);
        size_t total_persp = 0;
        size_t matched_persp = 0;

        auto accept_pair = [&](size_t pi, size_t ci) {
            used_prev[pi] = 1;
            used_curr[ci] = 1;
            auto& dst = mvps[ci];
            const auto& src = prev_mvps[pi];
            std::memcpy(dst.prev_model, src.model, sizeof(dst.model));
            std::memcpy(dst.prev_proj, src.proj, sizeof(dst.proj));
            dst.has_interp = true;
            dst.prev_fade = src.fade;
            dst.fade = std::min(1.0f, src.fade + 0.14f);  // Smooth ~235ms horizon fade-in
            ++matched_persp;
        };

        // Pass 1: Exact (vtx_key, tex_hash) global best-pair matching (trees, road, buildings, cars)
        std::unordered_map<uint64_t, std::vector<size_t>> prev_exact, curr_exact;
        prev_exact.reserve(prev_mvps.size());
        curr_exact.reserve(mvps.size());
        for (size_t i = 0; i < prev_mvps.size(); ++i) {
            if (prev_mvps[i].is_perspective && prev_mvps[i].vtx_key != 0) {
                uint64_t k = prev_mvps[i].vtx_key ^ (prev_mvps[i].tex_hash * 0x9E3779B97F4A7C15ull);
                prev_exact[k].push_back(i);
            }
        }
        for (size_t i = 0; i < mvps.size(); ++i) {
            if (mvps[i].is_perspective && mvps[i].vtx_key != 0) {
                ++total_persp;
                uint64_t k = mvps[i].vtx_key ^ (mvps[i].tex_hash * 0x9E3779B97F4A7C15ull);
                curr_exact[k].push_back(i);
            }
        }
        for (const auto& kv : curr_exact) {
            auto pit = prev_exact.find(kv.first);
            if (pit == prev_exact.end()) continue;
            pairs.clear();
            for (size_t ci : kv.second) {
                for (size_t pi : pit->second) {
                    float cost = camera_space_cost(prev_mvps[pi], mvps[ci], true, 1.0f);
                    if (cost < 2.25f) pairs.push_back(PairCand{cost, pi, ci});
                }
            }
            if (pairs.empty()) continue;
            std::sort(pairs.begin(), pairs.end(), [](const PairCand& a, const PairCand& b) { return a.cost < b.cost; });
            for (const auto& pc : pairs) {
                if (!used_prev[pc.pi] && !used_curr[pc.ci]) accept_pair(pc.pi, pc.ci);
            }
        }

        // Pass 2A: Animated-texture match (same vtx_key, tex_hash changed!)
        // Fixes flashing roadblock signs & animated checkpoint banners/flags!
        std::unordered_map<uint64_t, std::vector<size_t>> prev_vtx, curr_vtx;
        for (size_t i = 0; i < prev_mvps.size(); ++i) {
            if (!used_prev[i] && prev_mvps[i].is_perspective && prev_mvps[i].vtx_key != 0) {
                prev_vtx[prev_mvps[i].vtx_key].push_back(i);
            }
        }
        for (size_t i = 0; i < mvps.size(); ++i) {
            if (!used_curr[i] && mvps[i].is_perspective && mvps[i].vtx_key != 0) {
                curr_vtx[mvps[i].vtx_key].push_back(i);
            }
        }
        for (const auto& kv : curr_vtx) {
            auto pit = prev_vtx.find(kv.first);
            if (pit == prev_vtx.end()) continue;
            pairs.clear();
            for (size_t ci : kv.second) {
                for (size_t pi : pit->second) {
                    float cost = camera_space_cost(prev_mvps[pi], mvps[ci], false, 0.80f);
                    if (cost < 1.80f) pairs.push_back(PairCand{cost, pi, ci});
                }
            }
            if (pairs.empty()) continue;
            std::sort(pairs.begin(), pairs.end(), [](const PairCand& a, const PairCand& b) { return a.cost < b.cost; });
            for (const auto& pc : pairs) {
                if (!used_prev[pc.pi] && !used_curr[pc.ci]) accept_pair(pc.pi, pc.ci);
            }
        }

        // Pass 2B: Waving-geometry match (same tex_hash, animated vertex positions changed geom_hash!)
        // Fixes waving checkpoint flags & dynamic animated signs!
        std::unordered_map<uint64_t, std::vector<size_t>> prev_tex, curr_tex;
        for (size_t i = 0; i < prev_mvps.size(); ++i) {
            if (!used_prev[i] && prev_mvps[i].is_perspective && prev_mvps[i].tex_hash != 0) {
                prev_tex[prev_mvps[i].tex_hash].push_back(i);
            }
        }
        for (size_t i = 0; i < mvps.size(); ++i) {
            if (!used_curr[i] && mvps[i].is_perspective && mvps[i].tex_hash != 0) {
                curr_tex[mvps[i].tex_hash].push_back(i);
            }
        }
        for (const auto& kv : curr_tex) {
            auto pit = prev_tex.find(kv.first);
            if (pit == prev_tex.end()) continue;
            pairs.clear();
            for (size_t ci : kv.second) {
                for (size_t pi : pit->second) {
                    float cost = camera_space_cost(prev_mvps[pi], mvps[ci], true, 0.70f);
                    if (cost < 1.65f) pairs.push_back(PairCand{cost, pi, ci});
                }
            }
            if (pairs.empty()) continue;
            std::sort(pairs.begin(), pairs.end(), [](const PairCand& a, const PairCand& b) { return a.cost < b.cost; });
            for (const auto& pc : pairs) {
                if (!used_prev[pc.pi] && !used_curr[pc.ci]) accept_pair(pc.pi, pc.ci);
            }
        }

        // Only interpolate & smoothly fade genuinely new horizon spawns when scene is continuous
        if (total_persp > 0 && matched_persp * 100 >= total_persp * 60) {
            working->interp_ready = true;
            for (size_t i = 0; i < mvps.size(); ++i) {
                auto& m = mvps[i];
                if (!m.has_interp && m.is_perspective && m.mean_w > 4500.0f) {
                    // Spatial fade guard: NEVER fade-blink an animated sign/flag that already existed nearby!
                    bool had_nearby = false;
                    for (const auto& pm : prev_mvps) {
                        if (!pm.is_perspective) continue;
                        if (std::fabs(pm.cam_x - m.cam_x) < 1100.0f &&
                            std::fabs(pm.cam_y - m.cam_y) < 900.0f &&
                            std::fabs(pm.cam_z - m.cam_z) < 6000.0f) {
                            had_nearby = true;
                            break;
                        }
                    }
                    if (!had_nearby) {
                        m.prev_fade = 0.0f;
                        m.fade = 0.14f;
                    }
                }
            }
        } else {
            for (auto& m : mvps) {
                std::memcpy(m.prev_model, m.model, sizeof(m.model));
                std::memcpy(m.prev_proj, m.proj, sizeof(m.proj));
                m.has_interp = false;
                m.prev_fade = 1.0f;
                m.fade = 1.0f;
            }
        }
    }

    void commit_scene() {
        match_mvps_for_interp();
        prev_mvps = working->mvps;
        prev_overlay_seg = working->overlay_seg;

        auto ready = working;
        working = std::make_shared<SceneFrame>();
        {
            std::lock_guard<std::mutex> lk(mtx);
            published = std::move(ready);
            ++serial;
        }
        drew_this_frame = false;
    }

    void commit_legacy_fb(const uint16_t* fb320) {
        prev_mvps.clear();
        auto f = std::make_shared<SceneFrame>();
        f->is_legacy = true;
        f->is_racing = false;
        f->tex_gen = hd::g_tex_cache.tex_gen;
        f->legacy_rgba.resize(320 * 240);
        for (int i = 0; i < 320 * 240; ++i) {
            uint16_t px = fb320[i];
            int r = ((px >> 11) & 0x1F) * 255 / 31;
            int g = ((px >> 6) & 0x1F) * 255 / 31;
            int b = ((px >> 1) & 0x1F) * 255 / 31;
            f->legacy_rgba[i] = hd::pack_rgba(r, g, b, 255);
        }
        {
            std::lock_guard<std::mutex> lk(mtx);
            published = std::move(f);
            ++serial;
        }
    }

    void store_pause_snapshot(const std::vector<uint32_t>& rgba320x240) {
        std::lock_guard<std::mutex> lk(snap_mtx);
        snap_5551.resize(320 * 240);
        for (int y = 0; y < 240; ++y) {
            const uint32_t* src = &rgba320x240[static_cast<size_t>(239 - y) * 320];
            uint16_t* dst = &snap_5551[static_cast<size_t>(y) * 320];
            for (int x = 0; x < 320; ++x) {
                uint32_t c = src[x];
                uint16_t r5 = static_cast<uint16_t>((c & 0xFFu) >> 3);
                uint16_t g5 = static_cast<uint16_t>(((c >> 8) & 0xFFu) >> 3);
                uint16_t b5 = static_cast<uint16_t>(((c >> 16) & 0xFFu) >> 3);
                dst[x] = static_cast<uint16_t>((r5 << 11) | (g5 << 6) | (b5 << 1) | 1u);
            }
        }
        snap_valid = true;
    }

    void copy_pause_snapshot_to_rdram(uint8_t* rdram, uint32_t phys) {
        std::lock_guard<std::mutex> lk(snap_mtx);
        if (!snap_valid || snap_5551.size() != 320 * 240) return;
        if (phys < 0x00100000u || phys + 320u * 240u * 2u > 0x00800000u) return;
        for (int i = 0; i < 320 * 240; ++i) {
            uint32_t off = (phys + static_cast<uint32_t>(i * 2)) ^ 2u;
            *reinterpret_cast<uint16_t*>(&rdram[off]) = snap_5551[i];
        }
    }
};

inline FrameBridge g_bridge{};

// ============================================================================
// OpenGL 3.3 Core Hardware Renderer (4x MSAA + 4K UHD + 4x Super-Res Shaders)
// ============================================================================
class Renderer {
    GLuint scene_prog = 0;
    GLuint ui_prog = 0;
    GLuint blit_prog = 0;

    GLuint scene_vao = 0, scene_vbo = 0;
    size_t scene_vbo_cap = 0;

    GLuint ui_vao = 0, ui_vbo = 0;
    GLuint quad_vao = 0, quad_vbo = 0;

    // Resolve (1x) framebuffer + optional 4x MSAA renderbuffer FBO
    GLuint scene_fbo = 0, scene_color_tex = 0, scene_depth_rbo = 0;
    GLuint msaa_fbo = 0, msaa_color_rbo = 0, msaa_depth_rbo = 0;
    int fbo_w = 0, fbo_h = 0, fbo_samples = 1;
    int max_hw_samples = 1;

    GLuint snap_fbo = 0, snap_color_tex = 0;
    GLuint live_race_fbo = 0, live_race_tex = 0;
    bool has_live_race_shot = false;
    uint32_t live_race_frames = 0;
    GLuint legacy_tex = 0;
    GLuint white_tex = 0;
    GLuint ui_font_tex = 0;
    GLuint usa_icon_tex = 0;
    GLuint about_tex_bridge = 0;
    GLuint about_tex_highway = 0;

    struct GpuTexEntry {
        GLuint id = 0;
        uint32_t gen = 0;
        int max_lod = 0;
    };
    std::unordered_map<uint64_t, GpuTexEntry> gpu_textures;

    GLint loc_xform_mode = -1, loc_mvp = -1, loc_vp_xy = -1, loc_z_enabled = -1;
    GLint loc_x_scale = -1, loc_fog_vtx = -1, loc_fog_params = -1;
    GLint loc_tex = -1, loc_tex_info = -1, loc_wrap = -1, loc_tex_extra = -1;
    GLint loc_cc0_rgb = -1, loc_cc0_a = -1, loc_cc1_rgb = -1, loc_cc1_a = -1;
    GLint loc_prim = -1, loc_env = -1, loc_fog_col = -1;
    GLint loc_flags0 = -1, loc_flags1 = -1, loc_flags2 = -1;
    GLint loc_obj_fade = -1;

    GLint loc_ui_res = -1;
    GLint loc_ui_mode = -1;
    GLint loc_ui_tex = -1;
    GLint loc_blit_tex = -1;

    struct UiVert { float x, y, u, v, r, g, b, a; };
    struct UiBatch { uint32_t first, count; int mode; GLuint tex; };
    std::vector<UiVert> ui_verts;
    std::vector<UiBatch> ui_batches;

    static GLuint compile_shader(GLenum type, const char* src) {
        GLuint s = fn::CreateShader(type);
        fn::ShaderSource(s, 1, &src, nullptr);
        fn::CompileShader(s);
        GLint ok = 0;
        fn::GetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024] = {};
            fn::GetShaderInfoLog(s, sizeof(log) - 1, nullptr, log);
            std::fprintf(stderr, "[GLRenderer] Shader compile failed:\n%s\n", log);
            std::fflush(stderr);
            fn::DeleteShader(s);
            return 0;
        }
        return s;
    }

    static GLuint link_program(const char* vs_src, const char* fs_src) {
        GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
        GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
        if (!vs || !fs) {
            if (vs) fn::DeleteShader(vs);
            if (fs) fn::DeleteShader(fs);
            return 0;
        }
        GLuint p = fn::CreateProgram();
        fn::AttachShader(p, vs);
        fn::AttachShader(p, fs);
        fn::LinkProgram(p);
        fn::DeleteShader(vs);
        fn::DeleteShader(fs);
        GLint ok = 0;
        fn::GetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024] = {};
            fn::GetProgramInfoLog(p, sizeof(log) - 1, nullptr, log);
            std::fprintf(stderr, "[GLRenderer] Program link failed:\n%s\n", log);
            std::fflush(stderr);
            fn::DeleteProgram(p);
            return 0;
        }
        return p;
    }

    void destroy_scene_fbos() {
        if (msaa_fbo) {
            fn::DeleteFramebuffers(1, &msaa_fbo);
            fn::DeleteRenderbuffers(1, &msaa_color_rbo);
            fn::DeleteRenderbuffers(1, &msaa_depth_rbo);
            msaa_fbo = msaa_color_rbo = msaa_depth_rbo = 0;
        }
        if (scene_fbo) {
            fn::DeleteFramebuffers(1, &scene_fbo);
            glDeleteTextures(1, &scene_color_tex);
            fn::DeleteRenderbuffers(1, &scene_depth_rbo);
            scene_fbo = scene_color_tex = scene_depth_rbo = 0;
        }
        fbo_w = fbo_h = 0;
        fbo_samples = 1;
    }

    void ensure_scene_fbo(int w, int h, bool want_msaa) {
        int desired_samples = (want_msaa && fn::RenderbufferStorageMultisample && max_hw_samples >= 2)
                              ? std::min(4, max_hw_samples) : 1;
        if (scene_fbo && fbo_w == w && fbo_h == h && fbo_samples == desired_samples) return;
        destroy_scene_fbos();

        fbo_w = w;
        fbo_h = h;
        fbo_samples = 1;

        // 1x resolve FBO (always created for final blit & pause snapshot)
        fn::GenFramebuffers(1, &scene_fbo);
        fn::BindFramebuffer(GL_FRAMEBUFFER, scene_fbo);

        glGenTextures(1, &scene_color_tex);
        glBindTexture(GL_TEXTURE_2D, scene_color_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        fn::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, scene_color_tex, 0);

        fn::GenRenderbuffers(1, &scene_depth_rbo);
        fn::BindRenderbuffer(GL_RENDERBUFFER, scene_depth_rbo);
        fn::RenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        fn::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, scene_depth_rbo);

        // Optional 4x MSAA renderbuffer FBO (razor-smooth 3D car & track polygon edges!)
        if (desired_samples >= 2) {
            fn::GenFramebuffers(1, &msaa_fbo);
            fn::BindFramebuffer(GL_FRAMEBUFFER, msaa_fbo);

            fn::GenRenderbuffers(1, &msaa_color_rbo);
            fn::BindRenderbuffer(GL_RENDERBUFFER, msaa_color_rbo);
            fn::RenderbufferStorageMultisample(GL_RENDERBUFFER, desired_samples, GL_RGBA8, w, h);
            fn::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaa_color_rbo);

            fn::GenRenderbuffers(1, &msaa_depth_rbo);
            fn::BindRenderbuffer(GL_RENDERBUFFER, msaa_depth_rbo);
            fn::RenderbufferStorageMultisample(GL_RENDERBUFFER, desired_samples, GL_DEPTH_COMPONENT24, w, h);
            fn::FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msaa_depth_rbo);

            if (fn::CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
                fbo_samples = desired_samples;
            } else {
                fn::DeleteFramebuffers(1, &msaa_fbo);
                fn::DeleteRenderbuffers(1, &msaa_color_rbo);
                fn::DeleteRenderbuffers(1, &msaa_depth_rbo);
                msaa_fbo = msaa_color_rbo = msaa_depth_rbo = 0;
            }
        }
        fn::BindFramebuffer(GL_FRAMEBUFFER, 0);
    }

public:
    bool init() {
        if (!fn::load_all()) {
            std::fprintf(stderr, "[GLRenderer] Failed to load OpenGL 3.3 Core functions.\n");
            return false;
        }
        GLint hw_s = 1;
        glGetIntegerv(GL_MAX_SAMPLES, &hw_s);
        max_hw_samples = std::clamp(static_cast<int>(hw_s), 1, 8);

        static const char* kSceneVS = R"GLSL(
#version 330 core
layout(location = 0) in vec4 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_col;

uniform int u_xform_mode;  // 0 = 2D screen, 1 = 3D object*MVP, 2 = 3D pre-transformed 4D clip-space
uniform mat4 u_mvp;
uniform vec4 u_vp_xy;      // (vp_tx, vp_ty, vp_sx, vp_sy)
uniform int u_z_enabled;
uniform float u_x_scale;
uniform int u_fog_vtx;
uniform vec2 u_fog_params; // (fog_mul, fog_off)

out vec2 v_uv;
out vec4 v_col;

void main() {
    v_uv = a_uv;
    v_col = a_col;
    if (u_xform_mode == 1 || u_xform_mode == 2) {
        vec4 clip = (u_xform_mode == 1)
            ? (a_pos.x * u_mvp[0] + a_pos.y * u_mvp[1] + a_pos.z * u_mvp[2] + u_mvp[3])
            : a_pos;
        float nx_scale = u_vp_xy.z / 160.0;
        float nx_bias  = (u_vp_xy.x - 160.0) / 160.0;
        float ny_scale = u_vp_xy.w / 120.0;
        float ny_bias  = (120.0 - u_vp_xy.y) / 120.0;
        float ox = (nx_scale * clip.x + nx_bias * clip.w) * u_x_scale;
        float oy = (ny_scale * clip.y + ny_bias * clip.w);
        float oz = (u_z_enabled != 0) ? (clip.z * 0.80) : 0.0;
        gl_Position = vec4(ox, oy, oz, clip.w);
        if (u_xform_mode == 1 && u_fog_vtx != 0) {
            float ndc_z = (clip.w > 0.01) ? (clip.z / clip.w) : 1.0;
            v_col.a = clamp((ndc_z * u_fog_params.x + u_fog_params.y) / 255.0, 0.0, 1.0);
        }
    } else {
        float nx = ((a_pos.x - 160.0) / 160.0) * u_x_scale;
        float ny = (120.0 - a_pos.y) / 120.0;
        gl_Position = vec4(nx, ny, 0.0, 1.0);
    }
}
)GLSL";

        static const char* kSceneFS = R"GLSL(
#version 330 core
in vec2 v_uv;
in vec4 v_col;

uniform sampler2D u_tex;
uniform ivec4 u_tex_info;   // (w, h, scale, bilinear)
uniform ivec4 u_wrap;       // (cms, cmt, masks, maskt)
uniform ivec4 u_tex_extra;  // (max_lod, tex_detail, is_cutout, is_racing)
uniform ivec4 u_cc0_rgb;    // (a0, b0, c0, d0)
uniform ivec4 u_cc0_a;      // (Aa0, Ab0, Ac0, Ad0)
uniform ivec4 u_cc1_rgb;    // (a1, b1, c1, d1)
uniform ivec4 u_cc1_a;      // (Aa1, Ab1, Ac1, Ad1)
uniform vec4 u_prim;
uniform vec4 u_env;
uniform vec4 u_fog_col;
uniform ivec4 u_flags0;     // (two_cycle, copy_mode, fog_enabled, use_tex)
uniform ivec4 u_flags1;     // (alpha_cutout, alpha_cvg_sel, cvg_x_alpha, is_xlu_blend)
uniform ivec4 u_flags2;     // (color_mode, fog_mode, is_fillrect, is_texrect)
uniform float u_obj_fade;

out vec4 frag_color;

int wrap_mip(int c, int sz, int cm, int mask_sz) {
    if (sz <= 0) return 0;
    if ((cm & 2) != 0) return clamp(c, 0, sz - 1);
    int m = (mask_sz > 0) ? mask_sz : sz;
    int period = ((cm & 1) != 0) ? (m * 2) : m;
    int w = c % period;
    if (w < 0) w += period;
    if (((cm & 1) != 0) && w >= m) w = period - 1 - w;
    return min(w, sz - 1);
}

vec4 sample_bilinear_lod(vec2 uv_l0, int lod, int sc) {
    ivec2 msz = textureSize(u_tex, lod);
    vec2 sc_xy = vec2(msz) / vec2(max(1, u_tex_info.x), max(1, u_tex_info.y));
    vec2 p = uv_l0 * sc_xy - vec2(0.5);
    vec2 p0 = floor(p);
    vec2 f = clamp(p - p0, 0.0, 1.0);
    int ms = (u_wrap.z > 0) ? max(1, int(floor(float((1 << u_wrap.z) * sc) * sc_xy.x + 0.5))) : msz.x;
    int mt = (u_wrap.w > 0) ? max(1, int(floor(float((1 << u_wrap.w) * sc) * sc_xy.y + 0.5))) : msz.y;
    int u0 = wrap_mip(int(p0.x),     msz.x, u_wrap.x, ms);
    int u1 = wrap_mip(int(p0.x) + 1, msz.x, u_wrap.x, ms);
    int v0 = wrap_mip(int(p0.y),     msz.y, u_wrap.y, mt);
    int v1 = wrap_mip(int(p0.y) + 1, msz.y, u_wrap.y, mt);
    vec4 c00 = texelFetch(u_tex, ivec2(u0, v0), lod);
    vec4 c10 = texelFetch(u_tex, ivec2(u1, v0), lod);
    vec4 c01 = texelFetch(u_tex, ivec2(u0, v1), lod);
    vec4 c11 = texelFetch(u_tex, ivec2(u1, v1), lod);
    return mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);
}

vec4 sample_trilinear(vec2 uv_l0, float lod_f, int max_lod, int sc) {
    int l0 = clamp(int(floor(lod_f)), 0, max_lod);
    int l1 = min(l0 + 1, max_lod);
    float lf = clamp(lod_f - float(l0), 0.0, 1.0);
    vec4 s0 = sample_bilinear_lod(uv_l0, l0, sc);
    if (l1 == l0 || lf < 0.001) return s0;
    vec4 s1 = sample_bilinear_lod(uv_l0, l1, sc);
    return mix(s0, s1, lf);
}

// Clean 16-tap Anti-Ringed Catmull-Rom Bicubic for 4x HD textures at 1080p/1440p/4K!
// No double-CAS pixelation — silky smooth curves on cars AND razor-sharp photo detail on sprites!
vec4 sample_bicubic_clean(vec2 uv_l0, int tw, int th, int sc, bool gentle_sprite_pop) {
    vec2 p = uv_l0 - vec2(0.5);
    vec2 p0 = floor(p);
    vec2 f = clamp(p - p0, 0.0, 1.0);
    int ms = (u_wrap.z > 0) ? ((1 << u_wrap.z) * sc) : tw;
    int mt = (u_wrap.w > 0) ? ((1 << u_wrap.w) * sc) : th;

    int bx = int(p0.x);
    int by = int(p0.y);
    int ux0 = wrap_mip(bx - 1, tw, u_wrap.x, ms);
    int ux1 = wrap_mip(bx,     tw, u_wrap.x, ms);
    int ux2 = wrap_mip(bx + 1, tw, u_wrap.x, ms);
    int ux3 = wrap_mip(bx + 2, tw, u_wrap.x, ms);
    int vy0 = wrap_mip(by - 1, th, u_wrap.y, mt);
    int vy1 = wrap_mip(by,     th, u_wrap.y, mt);
    int vy2 = wrap_mip(by + 1, th, u_wrap.y, mt);
    int vy3 = wrap_mip(by + 2, th, u_wrap.y, mt);

    vec4 g00 = texelFetch(u_tex, ivec2(ux0, vy0), 0);
    vec4 g10 = texelFetch(u_tex, ivec2(ux1, vy0), 0);
    vec4 g20 = texelFetch(u_tex, ivec2(ux2, vy0), 0);
    vec4 g30 = texelFetch(u_tex, ivec2(ux3, vy0), 0);

    vec4 g01 = texelFetch(u_tex, ivec2(ux0, vy1), 0);
    vec4 g11 = texelFetch(u_tex, ivec2(ux1, vy1), 0);
    vec4 g21 = texelFetch(u_tex, ivec2(ux2, vy1), 0);
    vec4 g31 = texelFetch(u_tex, ivec2(ux3, vy1), 0);

    vec4 g02 = texelFetch(u_tex, ivec2(ux0, vy2), 0);
    vec4 g12 = texelFetch(u_tex, ivec2(ux1, vy2), 0);
    vec4 g22 = texelFetch(u_tex, ivec2(ux2, vy2), 0);
    vec4 g32 = texelFetch(u_tex, ivec2(ux3, vy2), 0);

    vec4 g03 = texelFetch(u_tex, ivec2(ux0, vy3), 0);
    vec4 g13 = texelFetch(u_tex, ivec2(ux1, vy3), 0);
    vec4 g23 = texelFetch(u_tex, ivec2(ux2, vy3), 0);
    vec4 g33 = texelFetch(u_tex, ivec2(ux3, vy3), 0);

    float fx = f.x, fx2 = fx * fx, fx3 = fx2 * fx;
    vec4 wx = vec4(
        -0.5 * fx + fx2 - 0.5 * fx3,
         1.0 - 2.5 * fx2 + 1.5 * fx3,
         0.5 * fx + 2.0 * fx2 - 1.5 * fx3,
        -0.5 * fx2 + 0.5 * fx3
    );
    float fy = f.y, fy2 = fy * fy, fy3 = fy2 * fy;
    vec4 wy = vec4(
        -0.5 * fy + fy2 - 0.5 * fy3,
         1.0 - 2.5 * fy2 + 1.5 * fy3,
         0.5 * fy + 2.0 * fy2 - 1.5 * fy3,
        -0.5 * fy2 + 0.5 * fy3
    );

    vec4 r0 = g00 * wx.x + g10 * wx.y + g20 * wx.z + g30 * wx.w;
    vec4 r1 = g01 * wx.x + g11 * wx.y + g21 * wx.z + g31 * wx.w;
    vec4 r2 = g02 * wx.x + g12 * wx.y + g22 * wx.z + g32 * wx.w;
    vec4 r3 = g03 * wx.x + g13 * wx.y + g23 * wx.z + g33 * wx.w;
    vec4 bic = r0 * wy.x + r1 * wy.y + r2 * wy.z + r3 * wy.w;

    // Strict anti-ringing clamp (clean edges, zero overshoot halos!)
    vec3 lo = min(min(g11.rgb, g21.rgb), min(g12.rgb, g22.rgb)) - vec3(0.015);
    vec3 hi = max(max(g11.rgb, g21.rgb), max(g12.rgb, g22.rgb)) + vec3(0.015);
    vec3 e = clamp(bic.rgb, max(vec3(0.0), lo), min(vec3(1.0), hi));
    float a = clamp(bic.a, 0.0, 1.0);

    // Subtle luma-only photo pop ONLY on 2D digitized sprites (Start/Finish Ladies & HUD)
    // while keeping 3D car paint completely smooth and pixelation-free!
    if (gentle_sprite_pop) {
        vec3 nb = mix(mix(g10.rgb, g20.rgb, fx), mix(g11.rgb, g21.rgb, fx), fy);
        vec3 nh = mix(mix(g12.rgb, g22.rgb, fx), mix(g13.rgb, g23.rgb, fx), fy);
        vec3 nd = mix(mix(g01.rgb, g11.rgb, fx), mix(g02.rgb, g12.rgb, fx), fy);
        vec3 nf = mix(mix(g21.rgb, g31.rgb, fx), mix(g22.rgb, g32.rgb, fx), fy);
        vec3 avg = (nb + nh + nd + nf) * 0.25;
        float le = dot(e, vec3(0.299, 0.587, 0.114));
        float la = dot(avg, vec3(0.299, 0.587, 0.114));
        float d = clamp((le - la) * 0.42, -0.08, 0.08);
        e = clamp(e + vec3(d), 0.0, 1.0);
    }
    return vec4(e, a);
}

vec4 sample_n64_tex(vec2 uv_nat) {
    int tw = u_tex_info.x;
    int th = u_tex_info.y;
    int sc = max(1, u_tex_info.z);
    int max_lod = u_tex_extra.x;
    int detail = u_tex_extra.y;
    bool is_cutout_tex = (u_tex_extra.z != 0);
    bool is_racing = (u_tex_extra.w != 0);
    vec2 uv = uv_nat * float(sc);

    if (u_tex_info.w == 0) {
        int ms = (u_wrap.z > 0) ? ((1 << u_wrap.z) * sc) : tw;
        int mt = (u_wrap.w > 0) ? ((1 << u_wrap.w) * sc) : th;
        int ui = wrap_mip(int(floor(uv.x)), tw, u_wrap.x, ms);
        int vi = wrap_mip(int(floor(uv.y)), th, u_wrap.y, mt);
        return texelFetch(u_tex, ivec2(ui, vi), 0);
    }

    vec2 dx = dFdx(uv);
    vec2 dy = dFdy(uv);
    float len_x = length(dx);
    float len_y = length(dy);
    float major_ax = max(len_x, len_y);
    float minor_ax = min(len_x, len_y);

    // Minification path ONLY for active 3D racing world (never blur Track Select / menu cards!)
    if (is_racing && major_ax > 1.50 && u_flags2.w == 0 && max_lod > 0) {
        float eff_ax = max(minor_ax, major_ax * 0.25);
        float lod_f = clamp(log2(max(eff_ax, 1.0)) - 0.35, 0.0, float(max_lod));
        vec4 res;
        if (major_ax > minor_ax * 1.65) {
            vec2 step_v = (len_x >= len_y ? dx : dy) * 0.25;
            vec4 s0 = sample_trilinear(uv - step_v * 1.5, lod_f, max_lod, sc);
            vec4 s1 = sample_trilinear(uv - step_v * 0.5, lod_f, max_lod, sc);
            vec4 s2 = sample_trilinear(uv + step_v * 0.5, lod_f, max_lod, sc);
            vec4 s3 = sample_trilinear(uv + step_v * 1.5, lod_f, max_lod, sc);
            res = (s0 + s1 + s2 + s3) * 0.25;
        } else {
            res = sample_trilinear(uv, lod_f, max_lod, sc);
        }
        if (is_cutout_tex && lod_f > 0.01) {
            res.a = clamp(res.a * (1.0 + lod_f * 0.22), 0.0, 1.0);
        }
        return res;
    }

    // Seamless sky / opaque 2D tile backdrop path:
    // Use clean level-0 bilinear on opaque TEXRECTs (zero sky tile stripes in ALL resolutions/modes!)
    if (u_flags2.w != 0 && !is_cutout_tex) {
        return sample_bilinear_lod(uv, 0, sc);
    }

    // Magnification & Menu path (1080p, 1440p, 4K UHD):
    if (detail != 2 && tw >= 4 && th >= 4) {
        return sample_bicubic_clean(uv, tw, th, sc, false);
    }
    return sample_bilinear_lod(uv, 0, sc);
}

vec3 eval_cc_rgb(int sel, bool is_c, vec4 comb, vec4 tex, vec4 shade) {
    if (sel == 0) return comb.rgb;
    if (sel == 1 || sel == 2) return tex.rgb;
    if (sel == 3) return u_prim.rgb;
    if (sel == 4) return shade.rgb;
    if (sel == 5) return u_env.rgb;
    if (sel == 6) return vec3(1.0);
    if (is_c) {
        if (sel == 7) return vec3(comb.a);
        if (sel == 8 || sel == 9) return vec3(tex.a);
        if (sel == 10) return vec3(u_prim.a);
        if (sel == 11) return vec3(shade.a);
        if (sel == 12) return vec3(u_env.a);
    }
    return vec3(0.0);
}

float eval_cc_a(int sel, bool is_c, float comb_a, float tex_a, float shade_a) {
    if (sel == 0) return is_c ? 1.0 : comb_a;
    if (sel == 1 || sel == 2) return tex_a;
    if (sel == 3) return u_prim.a;
    if (sel == 4) return shade_a;
    if (sel == 5) return u_env.a;
    if (sel == 6) return 1.0;
    return 0.0;
}

vec3 apply_grade(vec3 c, int mode) {
    if (mode == 2) return c;
    float luma = dot(c, vec3(0.3008, 0.5859, 0.1133));
    float sat = (mode == 0) ? 1.234 : 1.109;
    c = vec3(luma) + (c - vec3(luma)) * sat;
    if (mode == 0) {
        c = (c - vec3(120.0 / 255.0)) * (276.0 / 256.0) + vec3(125.0 / 255.0);
    }
    return clamp(c, 0.0, 1.0);
}

void main() {
    if (u_flags2.z != 0) {
        frag_color = vec4(apply_grade(v_col.rgb, u_flags2.x), 1.0);
        return;
    }

    vec4 shade = v_col;
    if (u_flags2.w == 0) {
        if (shade.r > 140.0/255.0 && shade.r < 165.0/255.0 &&
            shade.g > 140.0/255.0 && shade.g < 165.0/255.0 &&
            shade.b > 140.0/255.0 && shade.b < 165.0/255.0) {
            shade.rgb = vec3(220.0 / 255.0);
        }
    }

    vec4 tex = vec4(1.0);
    if (u_flags0.w != 0 && u_tex_info.x > 0) {
        tex = sample_n64_tex(v_uv);
    }

    if (u_flags0.y != 0) {
        if (tex.a <= 16.0 / 255.0) discard;
        frag_color = vec4(apply_grade(tex.rgb, u_flags2.x), 1.0);
        return;
    }

    vec4 comb = vec4(1.0);
    vec3 a = eval_cc_rgb(u_cc0_rgb.x, false, comb, tex, shade);
    vec3 b = eval_cc_rgb(u_cc0_rgb.y, false, comb, tex, shade);
    vec3 c = eval_cc_rgb(u_cc0_rgb.z, true,  comb, tex, shade);
    vec3 d = eval_cc_rgb(u_cc0_rgb.w, false, comb, tex, shade);
    vec3 out_rgb = clamp((a - b) * c + d, 0.0, 1.0);

    float aa = eval_cc_a(u_cc0_a.x, false, 1.0, tex.a, shade.a);
    float ab = eval_cc_a(u_cc0_a.y, false, 1.0, tex.a, shade.a);
    float ac = eval_cc_a(u_cc0_a.z, true,  1.0, tex.a, shade.a);
    float ad = eval_cc_a(u_cc0_a.w, false, 1.0, tex.a, shade.a);
    float out_a = clamp((aa - ab) * ac + ad, 0.0, 1.0);

    if (u_flags0.x != 0) {
        comb = vec4(out_rgb, out_a);
        a = eval_cc_rgb(u_cc1_rgb.x, false, comb, tex, shade);
        b = eval_cc_rgb(u_cc1_rgb.y, false, comb, tex, shade);
        c = eval_cc_rgb(u_cc1_rgb.z, true,  comb, tex, shade);
        d = eval_cc_rgb(u_cc1_rgb.w, false, comb, tex, shade);
        out_rgb = clamp((a - b) * c + d, 0.0, 1.0);

        aa = eval_cc_a(u_cc1_a.x, false, comb.a, tex.a, shade.a);
        ab = eval_cc_a(u_cc1_a.y, false, comb.a, tex.a, shade.a);
        ac = eval_cc_a(u_cc1_a.z, true,  comb.a, tex.a, shade.a);
        ad = eval_cc_a(u_cc1_a.w, false, comb.a, tex.a, shade.a);
        out_a = clamp((aa - ab) * ac + ad, 0.0, 1.0);
    }

    float horizon_feather = 1.0;
    if (u_flags0.z != 0) {
        if (u_flags2.y == 0) {
            // Arcade Light: crisp foreground/mid-range + smooth atmospheric blend + far-edge sky feather
            // so the blocky far-clip horizon cutoff melts invisibly into the sky backdrop!
            float f = clamp(shade.a, 0.0, 1.0);
            float near_haze = pow(f, 1.8) * 0.34;
            float horizon_blend = smoothstep(0.64, 0.98, f);
            float fog_w = mix(near_haze, 0.92, horizon_blend);
            out_rgb = mix(out_rgb, u_fog_col.rgb, fog_w);
            horizon_feather = 1.0 - smoothstep(0.85, 1.00, f) * 0.88;
        } else if (u_flags2.y == 1) {
            out_rgb = mix(out_rgb, u_fog_col.rgb, clamp(shade.a, 0.0, 1.0));
        }
        out_a = ((u_flags1.x != 0 || u_flags1.w != 0) && u_flags0.w != 0) ? tex.a : 1.0;
    }

    if (u_flags1.y != 0 && u_flags1.z == 0 && u_flags1.w == 0) {
        out_a = 1.0;
    }

    float alpha_thresh = (u_flags1.x != 0 && u_flags1.w == 0) ? 0.38 : (16.0 / 255.0);
    if (out_a <= alpha_thresh) discard;
    if (out_a >= 250.0 / 255.0) out_a = 1.0;

    float eased_fade = smoothstep(0.0, 1.0, clamp(u_obj_fade, 0.0, 1.0));
    out_a *= eased_fade * horizon_feather;
    if (out_a <= 0.01) discard;
    frag_color = vec4(apply_grade(out_rgb, u_flags2.x), out_a);
}
)GLSL";

        static const char* kUiVS = R"GLSL(
#version 330 core
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_col;
uniform vec2 u_res;
out vec2 v_uv;
out vec4 v_col;
void main() {
    float nx = (a_pos.x / u_res.x) * 2.0 - 1.0;
    float ny = 1.0 - (a_pos.y / u_res.y) * 2.0;
    gl_Position = vec4(nx, ny, 0.0, 1.0);
    v_uv = a_uv;
    v_col = a_col;
}
)GLSL";

        static const char* kUiFS = R"GLSL(
#version 330 core
in vec2 v_uv;
in vec4 v_col;
uniform int u_mode;
uniform sampler2D u_tex;
out vec4 frag_color;
void main() {
    if (u_mode == 1) {
        frag_color = texture(u_tex, v_uv) * v_col;
    } else if (u_mode == 2) {
        float d = texture(u_tex, v_uv).r;
        float w = clamp(fwidth(d) * 0.72, 0.006, 0.14);
        float a = smoothstep(0.5 - w, 0.5 + w, d);
        if (a <= 0.004) discard;
        frag_color = vec4(v_col.rgb, v_col.a * a);
    } else {
        frag_color = v_col;
    }
}
)GLSL";

        static const char* kBlitVS = R"GLSL(
#version 330 core
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    v_uv = a_uv;
}
)GLSL";

        static const char* kBlitFS = R"GLSL(
#version 330 core
in vec2 v_uv;
uniform sampler2D u_tex;
out vec4 frag_color;
void main() {
    frag_color = texture(u_tex, v_uv);
}
)GLSL";

        scene_prog = link_program(kSceneVS, kSceneFS);
        ui_prog = link_program(kUiVS, kUiFS);
        blit_prog = link_program(kBlitVS, kBlitFS);
        if (!scene_prog || !ui_prog || !blit_prog) return false;

        loc_xform_mode = fn::GetUniformLocation(scene_prog, "u_xform_mode");
        loc_mvp = fn::GetUniformLocation(scene_prog, "u_mvp");
        loc_vp_xy = fn::GetUniformLocation(scene_prog, "u_vp_xy");
        loc_z_enabled = fn::GetUniformLocation(scene_prog, "u_z_enabled");
        loc_x_scale = fn::GetUniformLocation(scene_prog, "u_x_scale");
        loc_fog_vtx = fn::GetUniformLocation(scene_prog, "u_fog_vtx");
        loc_fog_params = fn::GetUniformLocation(scene_prog, "u_fog_params");
        loc_tex = fn::GetUniformLocation(scene_prog, "u_tex");
        loc_tex_info = fn::GetUniformLocation(scene_prog, "u_tex_info");
        loc_wrap = fn::GetUniformLocation(scene_prog, "u_wrap");
        loc_tex_extra = fn::GetUniformLocation(scene_prog, "u_tex_extra");
        loc_cc0_rgb = fn::GetUniformLocation(scene_prog, "u_cc0_rgb");
        loc_cc0_a = fn::GetUniformLocation(scene_prog, "u_cc0_a");
        loc_cc1_rgb = fn::GetUniformLocation(scene_prog, "u_cc1_rgb");
        loc_cc1_a = fn::GetUniformLocation(scene_prog, "u_cc1_a");
        loc_prim = fn::GetUniformLocation(scene_prog, "u_prim");
        loc_env = fn::GetUniformLocation(scene_prog, "u_env");
        loc_fog_col = fn::GetUniformLocation(scene_prog, "u_fog_col");
        loc_flags0 = fn::GetUniformLocation(scene_prog, "u_flags0");
        loc_flags1 = fn::GetUniformLocation(scene_prog, "u_flags1");
        loc_flags2 = fn::GetUniformLocation(scene_prog, "u_flags2");
        loc_obj_fade = fn::GetUniformLocation(scene_prog, "u_obj_fade");

        loc_ui_res = fn::GetUniformLocation(ui_prog, "u_res");
        loc_ui_mode = fn::GetUniformLocation(ui_prog, "u_mode");
        loc_ui_tex = fn::GetUniformLocation(ui_prog, "u_tex");
        loc_blit_tex = fn::GetUniformLocation(blit_prog, "u_tex");

        fn::GenVertexArrays(1, &scene_vao);
        fn::GenBuffers(1, &scene_vbo);
        fn::BindVertexArray(scene_vao);
        fn::BindBuffer(GL_ARRAY_BUFFER, scene_vbo);
        fn::EnableVertexAttribArray(0);
        fn::VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(GlVertex), reinterpret_cast<void*>(0));
        fn::EnableVertexAttribArray(1);
        fn::VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(GlVertex), reinterpret_cast<void*>(16));
        fn::EnableVertexAttribArray(2);
        fn::VertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GlVertex), reinterpret_cast<void*>(24));

        fn::GenVertexArrays(1, &ui_vao);
        fn::GenBuffers(1, &ui_vbo);
        fn::BindVertexArray(ui_vao);
        fn::BindBuffer(GL_ARRAY_BUFFER, ui_vbo);
        fn::EnableVertexAttribArray(0);
        fn::VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVert), reinterpret_cast<void*>(0));
        fn::EnableVertexAttribArray(1);
        fn::VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UiVert), reinterpret_cast<void*>(8));
        fn::EnableVertexAttribArray(2);
        fn::VertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(UiVert), reinterpret_cast<void*>(16));

        static constexpr float kQuad[24] = {
            -1.0f, -1.0f, 0.0f, 1.0f,
             1.0f, -1.0f, 1.0f, 1.0f,
             1.0f,  1.0f, 1.0f, 0.0f,
            -1.0f, -1.0f, 0.0f, 1.0f,
             1.0f,  1.0f, 1.0f, 0.0f,
            -1.0f,  1.0f, 0.0f, 0.0f,
        };
        fn::GenVertexArrays(1, &quad_vao);
        fn::GenBuffers(1, &quad_vbo);
        fn::BindVertexArray(quad_vao);
        fn::BindBuffer(GL_ARRAY_BUFFER, quad_vbo);
        fn::BufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);
        fn::EnableVertexAttribArray(0);
        fn::VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, reinterpret_cast<void*>(0));
        fn::EnableVertexAttribArray(1);
        fn::VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, reinterpret_cast<void*>(8));
        fn::BindVertexArray(0);

        uint32_t white = 0xFFFFFFFFu;
        glGenTextures(1, &white_tex);
        glBindTexture(GL_TEXTURE_2D, white_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &white);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        glGenTextures(1, &legacy_tex);
        glBindTexture(GL_TEXTURE_2D, legacy_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 320, 240, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        fn::GenFramebuffers(1, &snap_fbo);
        fn::BindFramebuffer(GL_FRAMEBUFFER, snap_fbo);
        glGenTextures(1, &snap_color_tex);
        glBindTexture(GL_TEXTURE_2D, snap_color_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 320, 240, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        fn::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, snap_color_tex, 0);

        fn::GenFramebuffers(1, &live_race_fbo);
        fn::BindFramebuffer(GL_FRAMEBUFFER, live_race_fbo);
        glGenTextures(1, &live_race_tex);
        glBindTexture(GL_TEXTURE_2D, live_race_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 480, 270, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        fn::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, live_race_tex, 0);
        fn::BindFramebuffer(GL_FRAMEBUFFER, 0);

        // 4K-scalable Signed Distance Field font atlas (DejaVu Sans Bold)
        {
            auto atlas = ui_font::decode_atlas();
            glGenTextures(1, &ui_font_tex);
            glBindTexture(GL_TEXTURE_2D, ui_font_tex);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ui_font::kAtlasW, ui_font::kAtlasH, 0,
                         GL_RED, GL_UNSIGNED_BYTE, atlas.data());
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }

        // Embedded Cruis'n USA emblem icon texture (48x48 RGBA)
        glGenTextures(1, &usa_icon_tex);
        glBindTexture(GL_TEXTURE_2D, usa_icon_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, cruisn_icon::kWidth, cruisn_icon::kHeight, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, cruisn_icon::kPixelsRGBA);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        // Embedded original 16:9 showcase artwork for About the Game
        {
            auto b1 = about_art::unpack_rgba(about_art::kBannerBridge);
            glGenTextures(1, &about_tex_bridge);
            glBindTexture(GL_TEXTURE_2D, about_tex_bridge);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, about_art::kW, about_art::kH, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, b1.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

            auto b2 = about_art::unpack_rgba(about_art::kBannerHighway);
            glGenTextures(1, &about_tex_highway);
            glBindTexture(GL_TEXTURE_2D, about_tex_highway);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, about_art::kW, about_art::kH, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, b2.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }

        return true;
    }

    void sync_textures(uint32_t active_gen) {
        std::vector<hd::PendingTexUpload> uploads;
        hd::g_tex_cache.drain_uploads(uploads);
        for (const auto& up : uploads) {
            int max_lod = 0;
            if (fn::GenerateMipmap && up.w >= 2 && up.h >= 2) {
                int m = std::max(up.w, up.h);
                while (m > 1) { m >>= 1; ++max_lod; }
                max_lod = std::min(max_lod, 6);
            }
            GLuint tex = 0;
            auto it = gpu_textures.find(up.hash);
            if (it != gpu_textures.end()) {
                tex = it->second.id;
                it->second.gen = up.gen;
                it->second.max_lod = max_lod;
            } else {
                glGenTextures(1, &tex);
                gpu_textures.emplace(up.hash, GpuTexEntry{tex, up.gen, max_lod});
            }
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, max_lod > 0 ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, up.w, up.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, up.pixels.data());
            if (max_lod > 0) {
                fn::GenerateMipmap(GL_TEXTURE_2D);
            }
        }
        if (active_gen > 1 && gpu_textures.size() > 4096) {
            for (auto it = gpu_textures.begin(); it != gpu_textures.end(); ) {
                if (it->second.gen < active_gen) {
                    glDeleteTextures(1, &it->second.id);
                    it = gpu_textures.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }

    void render_frame(const SceneFrame& frame, float interp_t, int win_w, int win_h,
                      const qol::Settings& cfg, bool capture_pause_snap,
                      int& out_fb_w, int& out_fb_h) {
        sync_textures(frame.tex_gen);

        int rw = 1280, rh = 720;
        cfg.resolve_render_size(win_w, win_h, rw, rh);
        out_fb_w = rw;
        out_fb_h = rh;
        ensure_scene_fbo(rw, rh, cfg.msaa_4x);

        const bool is_wide = (cfg.aspect_mode == qol::ASPECT_16_9);
        const float wide_x_scale = is_wide ? (4.0f / 3.0f) / (16.0f / 9.0f) : 1.0f;

        const bool use_msaa = (msaa_fbo != 0 && fbo_samples >= 2);
        fn::BindFramebuffer(GL_FRAMEBUFFER, use_msaa ? msaa_fbo : scene_fbo);
        if (use_msaa) glEnable(GL_MULTISAMPLE);
        else glDisable(GL_MULTISAMPLE);

        glViewport(0, 0, rw, rh);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_TRUE);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClearDepth(1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (frame.is_legacy && frame.legacy_rgba.size() == 320 * 240) {
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glBindTexture(GL_TEXTURE_2D, legacy_tex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 320, 240, GL_RGBA, GL_UNSIGNED_BYTE, frame.legacy_rgba.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, cfg.tex_filter == qol::FILTER_BILINEAR ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, cfg.tex_filter == qol::FILTER_BILINEAR ? GL_LINEAR : GL_NEAREST);
            int lw = is_wide ? static_cast<int>(rh * (4.0f / 3.0f) + 0.5f) : rw;
            int lx = (rw - lw) / 2;
            glViewport(lx, 0, lw, rh);
            fn::UseProgram(blit_prog);
            fn::ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, legacy_tex);
            fn::Uniform1i(loc_blit_tex, 0);
            fn::BindVertexArray(quad_vao);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            fn::BindVertexArray(0);
        } else if (!frame.verts.empty() && !frame.cmds.empty()) {
            fn::BindBuffer(GL_ARRAY_BUFFER, scene_vbo);
            size_t bytes = frame.verts.size() * sizeof(GlVertex);
            if (bytes > scene_vbo_cap) {
                scene_vbo_cap = std::max(bytes, scene_vbo_cap * 2);
                fn::BufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(scene_vbo_cap), nullptr, GL_STREAM_DRAW);
            }
            fn::BufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), frame.verts.data());

            fn::UseProgram(scene_prog);
            fn::BindVertexArray(scene_vao);
            fn::ActiveTexture(GL_TEXTURE0);
            fn::Uniform1i(loc_tex, 0);
            glFrontFace(GL_CCW);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_SCISSOR_TEST);
            glEnable(GL_DEPTH_CLAMP);

            const int bilinear = (cfg.tex_filter == qol::FILTER_BILINEAR) ? 1 : 0;
            const float ox = is_wide ? (static_cast<float>(rw) - static_cast<float>(rh) * (4.0f / 3.0f)) * 0.5f : 0.0f;
            const float scale_43 = static_cast<float>(rh) / 240.0f;
            const bool allow_interp = frame.interp_ready && (interp_t < 0.999f);

            for (const auto& cmd : frame.cmds) {
                if (cmd.vtx_count == 0) continue;

                const bool full_sc_x = is_wide && (cmd.sc_ulx <= 16 && cmd.sc_lrx >= 304);
                int sx0, sx1;
                if (full_sc_x) {
                    sx0 = 0;
                    sx1 = rw;
                } else if (cmd.space_mode == SPACE_2D_FILL && is_wide) {
                    sx0 = std::clamp(static_cast<int>(std::floor(cmd.sc_ulx * (static_cast<float>(rw) / 320.0f))), 0, rw);
                    sx1 = std::clamp(static_cast<int>(std::ceil(cmd.sc_lrx * (static_cast<float>(rw) / 320.0f))), 0, rw);
                } else {
                    sx0 = std::clamp(static_cast<int>(std::floor(ox + cmd.sc_ulx * scale_43)), 0, rw);
                    sx1 = std::clamp(static_cast<int>(std::ceil(ox + cmd.sc_lrx * scale_43)), 0, rw);
                }
                int sy0 = std::clamp(static_cast<int>(std::floor(cmd.sc_uly * scale_43)), 0, rh);
                int sy1 = std::clamp(static_cast<int>(std::ceil(cmd.sc_lry * scale_43)), 0, rh);
                if (sx1 <= sx0 || sy1 <= sy0) continue;
                glScissor(sx0, rh - sy1, sx1 - sx0, sy1 - sy0);

                float obj_fade = 1.0f;
                if (cmd.mvp_idx >= 0 && cmd.mvp_idx < static_cast<int32_t>(frame.mvps.size())) {
                    const MvpEntry& m = frame.mvps[static_cast<size_t>(cmd.mvp_idx)];
                    obj_fade = allow_interp ? (m.prev_fade * (1.0f - interp_t) + m.fade * interp_t) : m.fade;
                }
                if (obj_fade <= 0.01f) continue;

                const bool z_active = (cmd.z_cmp != 0) || (cmd.z_upd != 0);
                if (z_active) {
                    glEnable(GL_DEPTH_TEST);
                    glDepthFunc(cmd.z_cmp ? GL_LEQUAL : GL_ALWAYS);
                } else {
                    glDisable(GL_DEPTH_TEST);
                }
                const bool suppress_fade_z = (obj_fade < 0.96f) && (cmd.alpha_cutout != 0 || cmd.is_cutout != 0);
                glDepthMask((cmd.z_upd && !suppress_fade_z) ? GL_TRUE : GL_FALSE);

                if (cmd.zmode == 3) {
                    glEnable(GL_POLYGON_OFFSET_FILL);
                    glPolygonOffset(-2.0f, -2.0f);
                } else if (cmd.z_cmp && !cmd.z_upd && !cmd.is_xlu_blend) {
                    // Prevent coplanar overlay Z-fighting on roadblock sign faces & checkpoint banners
                    glEnable(GL_POLYGON_OFFSET_FILL);
                    glPolygonOffset(-1.0f, -1.0f);
                } else {
                    glDisable(GL_POLYGON_OFFSET_FILL);
                }

                if (cmd.cull_mode == 1) {
                    glEnable(GL_CULL_FACE);
                    glCullFace(GL_BACK);
                } else if (cmd.cull_mode == 2) {
                    glEnable(GL_CULL_FACE);
                    glCullFace(GL_FRONT);
                } else {
                    glDisable(GL_CULL_FACE);
                }

                float x_sc = 1.0f;
                if (is_wide && (cmd.space_mode == SPACE_3D_PERSP || cmd.space_mode == SPACE_2D_HUD)) {
                    x_sc = wide_x_scale;
                }
                fn::Uniform1f(loc_x_scale, x_sc);
                fn::Uniform1i(loc_z_enabled, z_active ? 1 : 0);
                fn::Uniform1f(loc_obj_fade, obj_fade);

                if (cmd.mvp_idx >= 0 && cmd.mvp_idx < static_cast<int32_t>(frame.mvps.size())) {
                    const MvpEntry& m = frame.mvps[static_cast<size_t>(cmd.mvp_idx)];
                    float mat[16];
                    if (allow_interp && m.has_interp) {
                        const float omt = 1.0f - interp_t;
                        float im[16], ip[16];
                        for (int k = 0; k < 16; ++k) {
                            im[k] = m.prev_model[k] * omt + m.model[k] * interp_t;
                            ip[k] = m.prev_proj[k]  * omt + m.proj[k]  * interp_t;
                        }
                        FrameBridge::mul4x4(mat, im, ip);
                    } else {
                        std::memcpy(mat, m.mvp, sizeof(mat));
                    }
                    fn::Uniform1i(loc_xform_mode, 1);
                    fn::UniformMatrix4fv(loc_mvp, 1, GL_FALSE, mat);
                    fn::Uniform4f(loc_vp_xy, m.vp_tx, m.vp_ty, m.vp_sx, m.vp_sy);
                    fn::Uniform1i(loc_fog_vtx, m.fog_vtx ? 1 : 0);
                    fn::Uniform2f(loc_fog_params, m.fog_mul, m.fog_off);
                } else if (cmd.mvp_idx == -2) {
                    fn::Uniform1i(loc_xform_mode, 2);
                    fn::Uniform4f(loc_vp_xy, cmd.vp_tx, cmd.vp_ty, cmd.vp_sx, cmd.vp_sy);
                    fn::Uniform1i(loc_fog_vtx, 0);
                } else {
                    fn::Uniform1i(loc_xform_mode, 0);
                    fn::Uniform1i(loc_fog_vtx, 0);
                }

                GLuint bound_tex = white_tex;
                int tw = 0, th = 0, tsc = 1, max_lod = 0;
                if (cmd.use_tex && cmd.tex_hash != 0) {
                    auto it = gpu_textures.find(cmd.tex_hash);
                    if (it != gpu_textures.end()) {
                        bound_tex = it->second.id;
                        max_lod = it->second.max_lod;
                        tw = cmd.tex_w;
                        th = cmd.tex_h;
                        tsc = cmd.tex_scale;
                    }
                }
                glBindTexture(GL_TEXTURE_2D, bound_tex);
                fn::Uniform4i(loc_tex_info, tw, th, tsc, bilinear);
                fn::Uniform4i(loc_wrap, cmd.cms, cmd.cmt, cmd.masks, cmd.maskt);
                fn::Uniform4i(loc_tex_extra, max_lod, cfg.tex_detail, cmd.is_cutout, frame.is_racing ? 1 : 0);

                fn::Uniform4i(loc_cc0_rgb, cmd.cc_a0, cmd.cc_b0, cmd.cc_c0, cmd.cc_d0);
                fn::Uniform4i(loc_cc0_a, cmd.cc_Aa0, cmd.cc_Ab0, cmd.cc_Ac0, cmd.cc_Ad0);
                fn::Uniform4i(loc_cc1_rgb, cmd.cc_a1, cmd.cc_b1, cmd.cc_c1, cmd.cc_d1);
                fn::Uniform4i(loc_cc1_a, cmd.cc_Aa1, cmd.cc_Ab1, cmd.cc_Ac1, cmd.cc_Ad1);
                fn::Uniform4f(loc_prim, cmd.prim[0], cmd.prim[1], cmd.prim[2], cmd.prim[3]);
                fn::Uniform4f(loc_env, cmd.env[0], cmd.env[1], cmd.env[2], cmd.env[3]);
                fn::Uniform4f(loc_fog_col, cmd.fog[0], cmd.fog[1], cmd.fog[2], cmd.fog[3]);
                fn::Uniform4i(loc_flags0, cmd.two_cycle, cmd.copy_mode, cmd.fog_enabled, cmd.use_tex);
                fn::Uniform4i(loc_flags1, cmd.alpha_cutout, cmd.alpha_cvg_sel, cmd.cvg_x_alpha, cmd.is_xlu_blend);
                fn::Uniform4i(loc_flags2, cfg.color_mode, cfg.fog_mode, cmd.is_fillrect, cmd.is_texrect);

                glDrawArrays(GL_TRIANGLES, static_cast<GLint>(cmd.first_vtx), static_cast<GLsizei>(cmd.vtx_count));
            }
            glDisable(GL_DEPTH_CLAMP);
            glDisable(GL_POLYGON_OFFSET_FILL);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_CULL_FACE);
            glDepthMask(GL_TRUE);
            fn::BindVertexArray(0);
        }

        // Resolve 4x MSAA renderbuffer -> 1x scene_fbo texture cleanly!
        if (use_msaa) {
            glDisable(GL_MULTISAMPLE);
            fn::BindFramebuffer(GL_READ_FRAMEBUFFER, msaa_fbo);
            fn::BindFramebuffer(GL_DRAW_FRAMEBUFFER, scene_fbo);
            fn::BlitFramebuffer(0, 0, rw, rh, 0, 0, rw, rh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }

        if (frame.is_racing && !frame.is_legacy && live_race_fbo) {
            ++live_race_frames;
            if ((!has_live_race_shot && live_race_frames >= 35u) || (live_race_frames % 120u == 0u)) {
                fn::BindFramebuffer(GL_READ_FRAMEBUFFER, scene_fbo);
                fn::BindFramebuffer(GL_DRAW_FRAMEBUFFER, live_race_fbo);
                fn::BlitFramebuffer(0, 0, rw, rh, 0, 0, 480, 270, GL_COLOR_BUFFER_BIT, GL_LINEAR);
                has_live_race_shot = true;
            }
        }

        if (capture_pause_snap && frame.is_racing && !frame.is_legacy) {
            int cx0 = is_wide ? static_cast<int>((rw - rh * (4.0f / 3.0f)) * 0.5f) : 0;
            int cx1 = rw - cx0;
            fn::BindFramebuffer(GL_READ_FRAMEBUFFER, scene_fbo);
            fn::BindFramebuffer(GL_DRAW_FRAMEBUFFER, snap_fbo);
            fn::BlitFramebuffer(cx0, 0, cx1, rh, 0, 0, 320, 240, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            fn::BindFramebuffer(GL_FRAMEBUFFER, snap_fbo);
            std::vector<uint32_t> snap(320 * 240);
            glReadPixels(0, 0, 320, 240, GL_RGBA, GL_UNSIGNED_BYTE, snap.data());
            g_bridge.store_pause_snapshot(snap);
        }

        fn::BindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, win_w, win_h);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        SDL_Rect dst = qol::compute_present_rect(win_w, win_h, cfg);
        int dy0 = win_h - (dst.y + dst.h);
        int dy1 = win_h - dst.y;
        fn::BindFramebuffer(GL_READ_FRAMEBUFFER, scene_fbo);
        fn::BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        fn::BlitFramebuffer(0, 0, rw, rh, dst.x, dy0, dst.x + dst.w, dy1,
                            GL_COLOR_BUFFER_BIT, cfg.linear_present ? GL_LINEAR : GL_NEAREST);
        fn::BindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void begin_ui() {
        ui_verts.clear();
        ui_batches.clear();
    }

    void save_window_screenshot_bmp(const std::string& path, int win_w, int win_h) {
        if (win_w <= 0 || win_h <= 0) return;
        fn::BindFramebuffer(GL_FRAMEBUFFER, 0);
        std::vector<uint32_t> raw(static_cast<size_t>(win_w) * win_h);
        glReadPixels(0, 0, win_w, win_h, GL_RGBA, GL_UNSIGNED_BYTE, raw.data());
        std::vector<uint32_t> flipped(static_cast<size_t>(win_w) * win_h);
        for (int y = 0; y < win_h; ++y) {
            std::memcpy(&flipped[static_cast<size_t>(y) * win_w],
                        &raw[static_cast<size_t>(win_h - 1 - y) * win_w],
                        static_cast<size_t>(win_w) * 4);
        }
        hd::save_bmp_rgba(path, win_w, win_h, flipped);
    }

    void push_ui_quad(int mode, GLuint tex,
                      float x0, float y0, float x1, float y1,
                      float u0, float v0, float u1, float v1,
                      const qol::Color4& c_tl, const qol::Color4& c_tr,
                      const qol::Color4& c_br, const qol::Color4& c_bl) {
        uint32_t start = static_cast<uint32_t>(ui_verts.size());
        auto push = [&](float x, float y, float u, float v, const qol::Color4& c) {
            ui_verts.push_back({x, y, u, v, c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f});
        };
        push(x0, y0, u0, v0, c_tl);
        push(x1, y0, u1, v0, c_tr);
        push(x1, y1, u1, v1, c_br);
        push(x0, y0, u0, v0, c_tl);
        push(x1, y1, u1, v1, c_br);
        push(x0, y1, u0, v1, c_bl);
        if (!ui_batches.empty() && ui_batches.back().mode == mode && ui_batches.back().tex == tex) {
            ui_batches.back().count += 6u;
        } else {
            ui_batches.push_back({start, 6u, mode, tex});
        }
    }

    void ui_grad_rect(float x, float y, float w, float h,
                      qol::Color4 tl, qol::Color4 tr, qol::Color4 br, qol::Color4 bl) {
        if (w <= 0.0f || h <= 0.0f) return;
        push_ui_quad(0, 0, x, y, x + w, y + h, 0.0f, 0.0f, 1.0f, 1.0f, tl, tr, br, bl);
    }

    void ui_fill_rect(float x, float y, float w, float h, qol::Color4 c) {
        ui_grad_rect(x, y, w, h, c, c, c, c);
    }

    void ui_image(int img_id, float x, float y, float w, float h, uint8_t alpha = 255) {
        if (w <= 0.0f || h <= 0.0f) return;
        GLuint tex = about_tex_bridge;
        bool flip_v = false;
        switch (img_id) {
            case 0: tex = usa_icon_tex; break;
            case 1: tex = about_tex_bridge; break;
            case 2: tex = about_tex_highway; break;
            case 3:
                if (has_live_race_shot && live_race_tex) { tex = live_race_tex; flip_v = true; }
                else if (scene_color_tex && fbo_w > 0)   { tex = scene_color_tex; flip_v = true; }
                else                                     { tex = about_tex_bridge; }
                break;
            case 4:
                if (scene_color_tex && fbo_w > 0) { tex = scene_color_tex; flip_v = true; }
                else                              { tex = about_tex_highway; }
                break;
            default: break;
        }
        if (!tex) return;
        qol::Color4 tint{255, 255, 255, alpha};
        push_ui_quad(1, tex, x, y, x + w, y + h,
                     0.0f, flip_v ? 1.0f : 0.0f, 1.0f, flip_v ? 0.0f : 1.0f,
                     tint, tint, tint, tint);
    }

    float ui_measure_text(float px_size, const char* text) const {
        if (!text) return 0.0f;
        float w = 0.0f;
        for (const char* p = text; *p; ++p) {
            int ch = static_cast<unsigned char>(*p);
            if (ch < ui_font::kFirstChar || ch >= ui_font::kFirstChar + ui_font::kCharCount) ch = ' ';
            w += ui_font::kGlyphs[ch - ui_font::kFirstChar].adv * px_size;
        }
        return w;
    }

    void ui_text(float x, float y, float px_size, const char* text, qol::Color4 col, bool shadow = true) {
        if (!text || !*text || !ui_font_tex) return;
        const float baseline_y = y + px_size * 0.78f;
        const float inv_w = 1.0f / static_cast<float>(ui_font::kAtlasW);
        const float inv_h = 1.0f / static_cast<float>(ui_font::kAtlasH);
        const float cell_u = static_cast<float>(ui_font::kCellPx) * inv_w;
        const float cell_v = static_cast<float>(ui_font::kCellPx) * inv_h;

        auto emit_pass = [&](float ox, float oy, qol::Color4 c) {
            float pen_x = x + ox;
            for (const char* p = text; *p; ++p) {
                int ch = static_cast<unsigned char>(*p);
                if (ch < ui_font::kFirstChar || ch >= ui_font::kFirstChar + ui_font::kCharCount) ch = ' ';
                const auto& g = ui_font::kGlyphs[ch - ui_font::kFirstChar];
                if (ch != ' ') {
                    float gx0 = pen_x + g.xoff * px_size;
                    float gy0 = baseline_y + oy + g.yoff * px_size;
                    float gsz = g.size * px_size;
                    float u0 = static_cast<float>(g.u0) * inv_w;
                    float v0 = static_cast<float>(g.v0) * inv_h;
                    push_ui_quad(2, ui_font_tex, gx0, gy0, gx0 + gsz, gy0 + gsz,
                                 u0, v0, u0 + cell_u, v0 + cell_v, c, c, c, c);
                }
                pen_x += g.adv * px_size;
            }
        };

        if (shadow) {
            float sh = std::max(1.0f, px_size * 0.065f);
            uint8_t sa = static_cast<uint8_t>((static_cast<int>(col.a) * 185) / 255);
            emit_pass(sh, sh, qol::Color4{6, 4, 14, sa});
        }
        emit_pass(0.0f, 0.0f, col);
    }

    qol::UiPainter make_ui_painter() {
        qol::UiPainter p{};
        p.grad_rect = [this](float x, float y, float w, float h,
                             qol::Color4 tl, qol::Color4 tr, qol::Color4 br, qol::Color4 bl) {
            ui_grad_rect(x, y, w, h, tl, tr, br, bl);
        };
        p.fill_rect = [this](float x, float y, float w, float h, qol::Color4 c) {
            ui_fill_rect(x, y, w, h, c);
        };
        p.image = [this](int img_id, float x, float y, float w, float h, uint8_t alpha) {
            ui_image(img_id, x, y, w, h, alpha);
        };
        p.text = [this](float x, float y, float px_size, const char* txt, qol::Color4 c, bool shadow) {
            ui_text(x, y, px_size, txt, c, shadow);
        };
        p.measure_text = [this](float px_size, const char* txt) -> float {
            return ui_measure_text(px_size, txt);
        };
        p.has_live_race = has_live_race_shot;
        return p;
    }

    void flush_ui(int win_w, int win_h) {
        if (ui_verts.empty() || ui_batches.empty()) return;
        glViewport(0, 0, win_w, win_h);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        fn::UseProgram(ui_prog);
        fn::Uniform2f(loc_ui_res, static_cast<float>(win_w), static_cast<float>(win_h));
        fn::Uniform1i(loc_ui_tex, 0);
        fn::ActiveTexture(GL_TEXTURE0);
        fn::BindVertexArray(ui_vao);
        fn::BindBuffer(GL_ARRAY_BUFFER, ui_vbo);
        fn::BufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(ui_verts.size() * sizeof(UiVert)),
                       ui_verts.data(), GL_STREAM_DRAW);

        for (const auto& b : ui_batches) {
            fn::Uniform1i(loc_ui_mode, b.mode);
            if (b.mode != 0) {
                glBindTexture(GL_TEXTURE_2D, b.tex ? b.tex : white_tex);
            }
            glDrawArrays(GL_TRIANGLES, static_cast<GLint>(b.first), static_cast<GLsizei>(b.count));
        }
        fn::BindVertexArray(0);
    }

    void shutdown() {
        for (auto& kv : gpu_textures) glDeleteTextures(1, &kv.second.id);
        gpu_textures.clear();
        destroy_scene_fbos();
        if (snap_fbo) {
            fn::DeleteFramebuffers(1, &snap_fbo);
            glDeleteTextures(1, &snap_color_tex);
        }
        if (live_race_fbo) {
            fn::DeleteFramebuffers(1, &live_race_fbo);
            glDeleteTextures(1, &live_race_tex);
        }
        if (ui_font_tex) glDeleteTextures(1, &ui_font_tex);
        if (usa_icon_tex) glDeleteTextures(1, &usa_icon_tex);
        if (about_tex_bridge) glDeleteTextures(1, &about_tex_bridge);
        if (about_tex_highway) glDeleteTextures(1, &about_tex_highway);
        if (legacy_tex) glDeleteTextures(1, &legacy_tex);
        if (white_tex) glDeleteTextures(1, &white_tex);
        if (scene_vbo) fn::DeleteBuffers(1, &scene_vbo);
        if (scene_vao) fn::DeleteVertexArrays(1, &scene_vao);
        if (ui_vbo) fn::DeleteBuffers(1, &ui_vbo);
        if (ui_vao) fn::DeleteVertexArrays(1, &ui_vao);
        if (quad_vbo) fn::DeleteBuffers(1, &quad_vbo);
        if (quad_vao) fn::DeleteVertexArrays(1, &quad_vao);
        if (scene_prog) fn::DeleteProgram(scene_prog);
        if (ui_prog) fn::DeleteProgram(ui_prog);
        if (blit_prog) fn::DeleteProgram(blit_prog);
    }
};

}  // namespace glr
