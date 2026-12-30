#include "bindings49.h"
#include "controller100.hpp"
#include "release_output.hpp"
#include "qol_settings.hpp"
#include "cruisn_icon_rgba.hpp"
#include "hd_graphics.hpp"
#include "gl_renderer.hpp"
#include <SDL.h>
#include "stage99z7c2b_capture.hpp"
#include "stage99z7c2c_snapshot.hpp"
#include <cstring>
static z7c2c::Completed z7c2c_last;
extern "C" uint32_t stage99z7c2c_snapshot_source(uint32_t original,uint32_t dst){
    uint32_t chosen=original;
    const bool ok=z7c2c_last.choose(dst,chosen);
    std::printf("[Stage99Z7C2C Snapshot] original=%08x chosen=%08x dst=%08x frame=%u cb=%08x seg=%u %s\n",
        original,chosen,dst,z7c2c_last.serial,z7c2c_last.cb,z7c2c_last.seg,ok?"PASS":"FALLBACK");
    std::fflush(stdout);
    return chosen;
}
extern "C" void stage99z7c2c_snapshot_verify(const uint8_t* ram,uint32_t dst,uint32_t source){
    uint32_t expected=0;
    bool ok=z7c2c_last.choose(dst,expected) && expected==source;
    if(ok)ok=std::memcmp(ram+(dst&0xffffffu),ram+(source&0xffffffu),z7c2c::bytes)==0;
    std::printf("[Stage99Z7C2C SnapshotCopy] source=%08x dst=%08x bytes=%u %s\n",source,dst,z7c2c::bytes,ok?"PASS":"UNVERIFIED");
    std::fflush(stdout);
}

#include <mutex>
#include <atomic>
#include "stage99z6_standalone.hpp"
#include <chrono>
#include <time.h>
using Y3Clock=std::chrono::steady_clock;
static double y3_ms(Y3Clock::time_point a,Y3Clock::time_point b){return std::chrono::duration<double,std::milli>(b-a).count();}
static double y3_cpu(){
#ifdef _WIN32
 FILETIME created{},exited{},kernel{},user{}; if(!GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user))return -1.;
 auto ticks=[](FILETIME t){return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;};return double(ticks(kernel)+ticks(user))/10000.;
#else
 struct timespec t{}; if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)!=0)return -1.;return double(t.tv_sec)*1000.+double(t.tv_nsec)/1.e6;
#endif
}
static thread_local unsigned y3_tri=0,y3_rect=0;
// Only active race callback uses the experimental 30 Hz submission budget.
// Round up to whole milliseconds; no accumulating deadline or catch-up.
static constexpr unsigned y4_delay_us(long long elapsed_us) {
    return elapsed_us >= 33333 ? 0u :
        elapsed_us <= 0 ? 34u :
        (unsigned)((33333 - elapsed_us + 999) / 1000);
}
static_assert(y4_delay_us(0)==34 && y4_delay_us(17000)==17 &&
              y4_delay_us(27000)==7 && y4_delay_us(34000)==0,
              "frame budget arithmetic");

// Legacy terminal input is not used by standalone mode.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cstdint>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <signal.h>
#include "funcs.h"
#include "recomp.h"

#define CONT_RIGHT   0x0100
#define CONT_LEFT    0x0200
#define CONT_DOWN    0x0400
#define CONT_UP      0x0800
#define CONT_START   0x1000
#define CONT_Z       0x2000
#define CONT_B       0x4000
#define CONT_A       0x8000

static std::vector<uint8_t>* g_rdram = nullptr;
static volatile uint32_t g_active_fb_offset = 0x200000;
static volatile uint16_t g_current_buttons = 0;
static volatile int8_t   g_analog_x = 0;
static volatile int8_t   g_analog_y = 0;
static volatile bool     g_running = true;
// Stage99Z7C2A: completed frame ownership, shared by producer and presentation.
#include <condition_variable>
static std::condition_variable ready17;
static std::atomic<bool> racing17{false};
static std::mutex z7c2_frame_mutex;
static uint16_t g_completed_fb[320 * 240];
static std::atomic<bool> g_fb_ready{false};
#include "stage96_fps.hpp"
#include "pad.hpp"
#include "stage92b_scheduler.hpp"
extern "C" bool stage92b_armed();
extern "C" void stage92b_pump(uint8_t*,recomp_context*);

struct OsMesgQueue {
    uint32_t mtx;
    uint32_t validCount;
    uint32_t first;
    uint32_t msgCount;
    uint32_t msg;
    uint32_t mtQueue;
    uint32_t fullQueue;
};

static OsMesgQueue* g_vi_message_queue = nullptr;
// Read-only telemetry for timing and VI event delivery. No queue semantics changed.
static std::atomic<uint64_t> g_timer_vi_ticks{0};
static std::atomic<uint64_t> g_timer_vi_delivery_attempts{0};
static std::atomic<uint64_t> g_timer_mesg_send_calls{0};
static std::atomic<uint64_t> g_timer_mesg_recv_calls{0};
static std::atomic<uint64_t> g_timer_mesg_recv_empty_nonblock{0};
static std::atomic<uint64_t> g_timer_mesg_recv_empty_block{0};
static std::atomic<uint64_t> g_timer_set_event_calls{0};

extern "C" int32_t osRecvMesg(OsMesgQueue* mq, void** msg, int32_t flag) {
    g_timer_mesg_recv_calls.fetch_add(1, std::memory_order_relaxed);
    if (!mq) return -1;
    
    if (mq->validCount > 0) {
        if (msg && mq->msg) {
            uint32_t* msgArray = (uint32_t*)(uintptr_t)mq->msg;
            *msg = (void*)(uintptr_t)msgArray[mq->first];
        }
        mq->first = (mq->first + 1) % mq->msgCount;
        mq->validCount--;
        return 0; // Success
    }
    
    // If NOBLOCK (0) and queue is empty, return -1 to force the game state machine to poll again
    if (flag == 0) {
        g_timer_mesg_recv_empty_nonblock.fetch_add(1, std::memory_order_relaxed);
        return -1;
    }
    
    // Fallback for BLOCK (1) to prevent hard locks if thread yielding isn't fully implemented
    g_timer_mesg_recv_empty_block.fetch_add(1, std::memory_order_relaxed);
    if (msg) *msg = nullptr;
    return 0; 
}

extern "C" int32_t osSendMesg(OsMesgQueue* mq, void* msg, int32_t flag) {
    g_timer_mesg_send_calls.fetch_add(1, std::memory_order_relaxed);
    return 0;
}

extern "C" void osSetEventMesg(int event, OsMesgQueue* mq, void* msg) {
    g_timer_set_event_calls.fetch_add(1, std::memory_order_relaxed);
    if (event == 0 && mq) {
        g_vi_message_queue = mq;
    }
}

extern "C" void osViSwapBuffers(uint32_t vfb) {
    if (!g_rdram) return;
    uint32_t offset = vfb & 0x00FFFFFF;
    if (offset + (320 * 240 * 2) <= g_rdram->size()) g_active_fb_offset = offset;
}

extern "C" void osContGetReadData(uint32_t pad_addr) {
    if (!g_rdram || pad_addr == 0) return;
    uint32_t offset = pad_addr & 0x00FFFFFF;
    if (offset + 4 <= g_rdram->size()) {
        uint8_t* dest = &(*g_rdram)[offset];
        dest[0] = (g_current_buttons >> 8) & 0xFF;
        dest[1] = g_current_buttons & 0xFF;
        dest[2] = (uint8_t)g_analog_x;
        dest[3] = (uint8_t)g_analog_y;
    }
}

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);

static volatile int g_vblank_interrupt_pending = 0;

Uint32 vblank_timer_callback(Uint32 interval, void* param) {
    if (qol::g_menu_open.load(std::memory_order_acquire)) {
        return interval;
    }
    g_timer_vi_ticks.fetch_add(1, std::memory_order_relaxed);
    g_vblank_interrupt_pending = 1;
    if (g_vi_message_queue) {
        g_timer_vi_delivery_attempts.fetch_add(1, std::memory_order_relaxed);
        osSendMesg(g_vi_message_queue, (void*)0x2, 0);
    }
    return interval;
}


#include <cstring>
static std::vector<uint8_t> g_rom_be;
#include "cruisn_audio_stage29_validator_replay.hpp" // CRUISN_AUDIO_STAGE29_ORIGINAL_VALIDATOR_REPLAY_V1
extern "C" uint32_t cusa29_authentic_validate_on_clone(uint8_t*, uint32_t);
static Cusa29ValidatorReplay g_cusa29_replay;
extern "C" void cusa29_run_replay(uint8_t* rdram) {
    g_cusa29_replay.run(g_rom_be,rdram,cusa29_authentic_validate_on_clone);
}
#include "cruisn_audio_stage28_reader_rehearsal.hpp" // CRUISN_AUDIO_STAGE28_READER_REHEARSAL_V1
static Cusa28ReaderRehearsal g_cusa28_reader;
extern "C" void cusa28_rehearse_reader(uint8_t* rdram) {
    g_cusa28_reader.run(g_rom_be, rdram);
}
#include "cruisn_audio_stage27_shadow.hpp" // CRUISN_AUDIO_STAGE27_GUARDED_BOOT_V1
static Cusa27ShadowBoot g_cusa27_boot;
extern "C" void cusa27_shadow_boot(uint8_t* rdram) {
    g_cusa27_boot.boot(g_rom_be, rdram);
}
extern "C" void cusa27_shadow_request(uint32_t sid, uint32_t source, uint32_t guest_valid) {
    g_cusa27_boot.request(sid, source, guest_valid);
}

volatile uint32_t g_active_overlay_seg = 3;
extern "C" { extern volatile uint32_t g_cur_seg2_fn; extern volatile uint32_t g_prev_seg2_fn;
                extern volatile uint32_t g_cur_seg2_lbl; }
static bool diagnostics19=false;
extern "C" bool diagnostics20(){return diagnostics19;}
static void copy_rom_to_rdram_swapped(uint8_t* rdram, uint32_t rom_start, uint32_t rom_end, uint32_t vram_start, uint32_t bss_start, uint32_t bss_end) {
    uint32_t phys = vram_start & 0x00FFFFFF;
    uint32_t size = (rom_end > rom_start) ? (rom_end - rom_start) : 0;
    for (uint32_t i = 0; i < size && (rom_start + i < g_rom_be.size()); ++i) {
        rdram[(phys + i) ^ 3] = g_rom_be[rom_start + i];
    }
    if (bss_end > bss_start) {
        uint32_t bss_phys = bss_start & 0x00FFFFFF;
        uint32_t bss_sz = bss_end - bss_start;
        memset(&rdram[bss_phys], 0, bss_sz);
    }
    if (vram_start == E9_BIND_60814FF214BAD4258FA0 && rom_start == 0x03E6F0u) g_active_overlay_seg = 2;
    else if (vram_start == E9_BIND_60814FF214BAD4258FA0 && rom_start == 0x05EA10u) g_active_overlay_seg = 3;
    if(diagnostics19){printf("[SegmentLoader] Loaded ROM 0x%06X..0x%06X -> VRAM 0x%08X (BSS 0x%08X..0x%08X)\n",
           rom_start, rom_end, vram_start, bss_start, bss_end);
    fflush(stdout);}
}


// --- HLE DMA, VI SwapBuffer, and Fast3D Display List Processor ---

#include <signal.h>

static void sigint_handler(int) {
    printf("\n[Exit] Caught SIGINT (Ctrl+C), exiting immediately.\n");
    fflush(stdout);
    std::fflush(nullptr); std::_Exit(0);
}

// Legacy web viewer removed; standalone uses SDL only.

// CRUISN_NINTENDO_PERMANENT_V5
// Nintendo startup-logo presentation workaround (v3 teeth + v4 seam).
// Does NOT modify RDRAM, rasterization, textures, physics, or game logic.
// OFF only for explicit A/B: CRUISN_NINTENDO_CLEANUP=0 ./cruisn_pc
static const bool g_nintendo_cleanup_v5_enabled = []() -> bool {
    const char* s = std::getenv("CRUISN_NINTENDO_CLEANUP");
    return !(s && s[0] == '0' && s[1] == '\0');
}();
static inline bool nintendo_red_v5(uint16_t p) {
    const int r = (p >> 11) & 31, g = (p >> 6) & 31, b = (p >> 1) & 31;
    return r >= 13 && 2*r > 3*g && 2*r > 3*b;
}
static inline bool nintendo_black_v5(uint16_t p) {
    return ((p >> 11) & 31) < 5 && ((p >> 6) & 31) < 5 &&
           ((p >> 1) & 31) < 5;
}
static inline bool nintendo_white_v5(uint16_t p) {
    const int r = (p >> 11) & 31, g = (p >> 6) & 31, b = (p >> 1) & 31;
    const int hi = std::max(r, std::max(g, b));
    const int lo = std::min(r, std::min(g, b));
    return lo >= 23 && hi - lo <= 5;
}
static inline bool nintendo_pink_v5(uint16_t p) {
    const int r = (p >> 11) & 31, g = (p >> 6) & 31, b = (p >> 1) & 31;
    return r >= 18 && r - g >= 5 && r - b >= 5;
}
static void nintendo_cleanup_present_v5() {
    if (!g_nintendo_cleanup_v5_enabled) return;
    auto px = [](int x, int y) -> uint16_t {
        return g_completed_fb[y * 320 + x];
    };

    // v3: find the long, bottom red bar, then 6 isolated pairs at 32px spacing.
    int bottom = -1;
    for (int y = 97; y <= 106; ++y) {
        int run = 0, longest = 0;
        for (int x = 62; x <= 258; ++x) {
            if (nintendo_red_v5(px(x, y))) {
                ++run;
                if (run > longest) longest = run;
            } else {
                run = 0;
            }
        }
        if (longest >= 170) bottom = y;
    }
    int starts[6] = {};
    int pairs = 0;
    if (bottom >= 100 && bottom <= 104) {
        const int y = bottom + 1;
        for (int x = 48; x <= 250;) {
            if (!nintendo_red_v5(px(x, y))) { ++x; continue; }
            const int first = x;
            while (x <= 250 && nintendo_red_v5(px(x, y))) ++x;
            const int last = x - 1;
            if (last - first + 1 != 2 || first <= 48 || last >= 250 ||
                !nintendo_black_v5(px(first-1,y)) ||
                !nintendo_black_v5(px(last+1,y))) continue;
            bool isolated = true;
            for (int j = first; j <= last; ++j) {
                if (!nintendo_red_v5(px(j, bottom)) ||
                    !nintendo_black_v5(px(j, y+1))) {
                    isolated = false;
                    break;
                }
            }
            if (isolated) {
                if (pairs < 6) starts[pairs] = first;
                ++pairs;
            }
        }
    }
    bool teeth_signature = (pairs == 6 && starts[0] >= 50 && starts[0] <= 60);
    if (teeth_signature) {
        for (int i = 1; i < 6; ++i)
            if (starts[i] - starts[i-1] != 32) teeth_signature = false;
    }
    if (teeth_signature) {
        const int y = bottom + 1;
        for (int i = 0; i < 6; ++i) {
            const uint16_t background = px(starts[i] - 1, y);
            g_completed_fb[y * 320 + starts[i]] = background;
            g_completed_fb[y * 320 + starts[i] + 1] = background;
        }
    }

    // v4: verify the complete white/pink/red/black logo-specific signature.
    int white_above = 0, white_seam = 0, pink_seam = 0;
    int red_below = 0, red_bottom = 0, black_under = 0;
    for (int x = 63; x <= 259; ++x) {
        white_above += nintendo_white_v5(px(x, 97));
        white_seam  += nintendo_white_v5(px(x, 98));
        pink_seam   += nintendo_pink_v5(px(x, 98));
        red_below   += nintendo_red_v5(px(x, 99));
        red_bottom  += nintendo_red_v5(px(x, 103));
        black_under += nintendo_black_v5(px(x, 104));
    }
    bool seam_signature = white_above >= 190 && white_seam >= 25 &&
                          pink_seam >= 70 && red_below >= 180 &&
                          red_bottom >= 190 && black_under >= 190;
    if (seam_signature) {
        for (int x : {70, 102, 134})
            if (!nintendo_pink_v5(px(x, 98))) seam_signature = false;
        for (int x : {86, 118, 150})
            if (!nintendo_white_v5(px(x, 98))) seam_signature = false;
    }
    int seam_replaced = 0;
    if (seam_signature) {
        for (int x = 63; x <= 259; ++x) {
            if (!nintendo_white_v5(px(x, 98))) {
                g_completed_fb[98 * 320 + x] = px(x, 97);
                ++seam_replaced;
            }
        }
    }
    // Brief confirmation, no per-frame log spam.
    static unsigned tooth_reports = 0, seam_reports = 0;
    if (teeth_signature && tooth_reports++ == 0)
        std::printf("[NintendoFinalV5] removed=12 teeth pixels\n");
    if (seam_signature && seam_reports++ == 0)
        std::printf("[NintendoFinalV5] seam row=98 replaced=%d pixels\n", seam_replaced);
}

#include "pause_fb.hpp"
// Only successful HLE presentation updates this value, on the game thread.
static uint32_t yb_presented_phys=0;
extern "C" int32_t stage99yb_pause_fb(uint8_t* rdram,int32_t guest){
    const uint32_t table[3]={(uint32_t)MEM_W(0,E9_BIND_9D03EC84D57AA36997F7),
        (uint32_t)MEM_W(0,E9_BIND_5E077B4966963191DABD),(uint32_t)MEM_W(0,E9_BIND_AB3841E11A7BDC388ABB)};
    uint32_t vi=0;std::memcpy(&vi,rdram+0x04400004u,sizeof vi);
    const int match=yb_resolve(guest,yb_presented_phys,table);
    if(match<0 || vi!=yb_presented_phys || !g_fb_ready ||
       (uint32_t)MEM_W(0,E9_BIND_0750E8B5778C2F168064)!=2u){
        std::printf("[Stage99YB Refuse] guest=%d presented=%08x vi=%08x table=%08x,%08x,%08x\n",guest,yb_presented_phys,vi,table[0],table[1],table[2]);
        std::fflush(stdout);std::abort();
    }
    std::printf("[Stage99YB PauseFB] guest=%d resolved=%d phys=%08x table=%08x\n",guest,match,yb_presented_phys,table[match]);std::fflush(stdout);
    return match;
}
extern "C" void hle_osViSwapBuffer(uint8_t* rdram, uint32_t fb_vram) {
    uint32_t phys = fb_vram & 0x00FFFFFFu;
    if (phys >= 0x00100000u && phys + 320 * 240 * 2 <= 0x00800000u) {
        g_active_fb_offset = phys;
        yb_presented_phys=phys;
        *(uint32_t*)&rdram[0x04400004] = phys;
        *(uint32_t*)&rdram[0x04400000] = 0x00000302u;
        std::lock_guard<std::mutex> z7c2_lock(z7c2_frame_mutex);
        const uint8_t* raw_fb = &rdram[phys];
        for (int px_i = 0; px_i < 320 * 240; ++px_i) {
            uint32_t byte_off = (px_i * 2) ^ 2;
            g_completed_fb[px_i] = *(const uint16_t*)&raw_fb[byte_off];
        }
        if (glr::g_bridge.drew_this_frame) {
            glr::g_bridge.commit_scene();
            glr::g_bridge.copy_pause_snapshot_to_rdram(rdram, phys);
        } else {
            glr::g_bridge.commit_legacy_fb(g_completed_fb);
        }
        g_fb_ready = true;
        stage96_swaps.fetch_add(1,std::memory_order_release);
        ready17.notify_one();
    }
    MEM_W(0, E9_BIND_C710913027D807066910) = -1;
}

extern "C" void hle_dma_request(uint8_t* rdram, recomp_context* ctx) {
    uint32_t req = (uint32_t)ctx->r4;
    uint32_t rom_addr = (uint32_t)MEM_W(0x0C, req) & 0x00FFFFFFu;
    uint32_t ram_vram = (uint32_t)MEM_W(0x10, req);
    uint32_t size     = (uint32_t)MEM_W(0x14, req);
    uint32_t flags    = (uint32_t)MEM_W(0x18, req);

    static int dma_log = 0;
    if (dma_log++ < 25) {
        printf("[DMA] req=0x%08X ROM=0x%06X -> RAM=0x%08X (size=0x%X, flags=0x%X)\n",
               req, rom_addr, ram_vram, size, flags);
        fflush(stdout);
    }

    if ((flags & 1) == 0 && size > 0 && size < 0x400000u) {
        copy_rom_to_rdram_swapped(rdram, rom_addr, rom_addr + size, ram_vram, 0, 0);
    }
    MEM_W(0x18, req) = (int32_t)(flags | 0x8000u);
    MEM_W(0, E9_BIND_F2CA0903608D31374FE2) = 0;

    uint32_t cb = (uint32_t)MEM_W(0x08, req);
    if (cb != 0) {
        recomp_context cb_ctx = *ctx;
        cb_ctx.f_odd = &cb_ctx.f0.u32h;
        cb_ctx.r4 = (int32_t)req;
        func_80111150(rdram, &cb_ctx);
    }
    ctx->r2 = (int32_t)req;
}

static uint32_t g_rsp_segments[16] = {0};
static uint32_t g_cimg_addr = 0x00165800u;
static uint32_t g_timg_addr = 0;
static uint8_t  g_timg_fmt = 0;
static uint8_t  g_timg_siz = 0;
static uint16_t g_timg_width = 32;
static uint16_t g_fill_color = 0x0001u;
static uint16_t g_prim_color = 0xFFFFu;
static uint16_t g_env_color  = 0xFFFFu;
static uint8_t  g_prim_r = 255, g_prim_g = 255, g_prim_b = 255, g_prim_a = 255;
static uint8_t  g_env_r  = 255, g_env_g  = 255, g_env_b  = 255, g_env_a  = 255;
static bool      g_cc_uses_tex   = true;
static bool      g_cc_uses_shade = false;
static bool      g_cc_uses_prim  = false;
static bool      g_cc_uses_env   = false;
static uint8_t   g_cc_a0 = 1, g_cc_b0 = 15, g_cc_c0 = 4, g_cc_d0 = 7;
static uint8_t   g_cc_Aa0 = 1, g_cc_Ab0 = 7, g_cc_Ac0 = 4, g_cc_Ad0 = 7;
static uint8_t   g_cc_a1 = 0, g_cc_b1 = 15, g_cc_c1 = 16, g_cc_d1 = 7;
static uint8_t   g_cc_Aa1 = 0, g_cc_Ab1 = 7, g_cc_Ac1 = 7, g_cc_Ad1 = 7;
static uint32_t  g_geometry_mode = 0x00002205u;
static uint32_t  g_othermode_l   = 0x00504240u;
static uint32_t  g_othermode_h   = 0x00000000u;
static float     g_zbuf[320 * 240];
static int       g_scissor_ulx = 0, g_scissor_uly = 0, g_scissor_lrx = 320, g_scissor_lry = 240;
static bool      g_tlut_loaded = false;

struct RspTile {
    uint8_t  fmt = 0;
    uint8_t  siz = 2;
    uint16_t line = 0;
    uint16_t tmem = 0;
    uint8_t  pal = 0;
    uint8_t  cmt = 0, maskt = 0, shiftt = 0;
    uint8_t  cms = 0, masks = 0, shifts = 0;
    int      uls = 0, ult = 0, lrs = -1, lrt = -1;
};
static RspTile  g_tiles[8];
static uint8_t  g_tmem[4096];
static uint16_t g_tlut[256];

struct RspVtx {
    float x, y, z, w;
    float ox, oy, oz;
    float sx, sy, sz;
    float s, t;
    uint8_t r, g, b, a;
    int32_t mvp_idx = -1;
    bool valid_w = false;
};
static RspVtx g_rsp_vtx[32];

static float g_proj_mtx[4][4] = {{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};
static float g_model_mtx[4][4] = {{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};
static float g_model_stack[16][4][4];
static int   g_model_sp = 0;
static float g_mvp_mtx[4][4] = {{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};
static float g_vp_scale[3] = {160.0f, 120.0f, 511.0f};
static float g_vp_trans[3] = {160.0f, 120.0f, 511.0f};
static float g_tex_scale_s = 1.0f;
static float g_tex_scale_t = 1.0f;
static uint8_t g_fog_r = 180, g_fog_g = 140, g_fog_b = 120, g_fog_a = 255;
static int16_t g_fog_mul = 0;
static int16_t g_fog_off = 0;
static bool    g_fog_params_set = false;

static void mtx_mul(float out[4][4], const float a[4][4], const float b[4][4]) {
    float res[4][4];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            res[r][c] = a[r][0]*b[0][c] + a[r][1]*b[1][c] + a[r][2]*b[2][c] + a[r][3]*b[3][c];
        }
    }
    memcpy(out, res, sizeof(res));
}

static bool g_is_perspective_proj = false;
static void update_mvp() {
    mtx_mul(g_mvp_mtx, g_model_mtx, g_proj_mtx);
    g_is_perspective_proj = (std::fabs(g_proj_mtx[2][3]) > 0.01f) ||
                            (std::fabs(g_mvp_mtx[0][3]) > 0.01f) ||
                            (std::fabs(g_mvp_mtx[1][3]) > 0.01f) ||
                            (std::fabs(g_mvp_mtx[2][3]) > 0.01f);
}

static inline uint32_t resolve_rsp_addr(uint32_t seg_addr) {
    uint32_t seg = (seg_addr >> 24) & 0x0Fu;
    uint32_t off = seg_addr & 0x00FFFFFFu;
    if (seg < 16 && g_rsp_segments[seg] != 0) {
        return (g_rsp_segments[seg] + off) & 0x007FFFFFu;
    }
    return off & 0x007FFFFFu;
}

static inline int wrap_tex_coord(int c, int size, uint8_t cm, uint8_t mask) {
    if (size <= 0) size = 32;
    if (cm & 2) { // G_TX_CLAMP
        if (c < 0) return 0;
        if (c >= size) return size - 1;
        return c;
    }
    int m = (mask > 0) ? (1 << mask) : size;
    int period = (cm & 1) ? (m * 2) : m;
    int wrapped;
 if ((period & (period-1)) == 0) wrapped = unsigned(c) & unsigned(period-1);
 else { wrapped = c % period; if (wrapped < 0) wrapped += period; }
    if ((cm & 1) && wrapped >= m) { // G_TX_MIRROR
        wrapped = period - 1 - wrapped;
    }
    return wrapped < size ? wrapped : (size - 1);
}

static void sample_tmem_texel_rgba(const RspTile& tile, int u, int v, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
    int w = (tile.lrs >= tile.uls) ? (((tile.lrs - tile.uls) >> 2) + 1) : ((tile.masks > 0) ? (1 << tile.masks) : 32);
    int h = (tile.lrt >= tile.ult) ? (((tile.lrt - tile.ult) >> 2) + 1) : ((tile.maskt > 0) ? (1 << tile.maskt) : 32);
    if (w <= 0) w = (tile.masks > 0) ? (1 << tile.masks) : 32;
    if (h <= 0) h = (tile.maskt > 0) ? (1 << tile.maskt) : 32;

    u = wrap_tex_coord(u, w, tile.cms, tile.masks);
    v = wrap_tex_coord(v, h, tile.cmt, tile.maskt);

    uint32_t base_bytes = (tile.tmem * 8) & 0xFFFu;
    uint32_t row_bytes  = tile.line * 8;
    if (row_bytes == 0) {
        if (tile.siz == 2) row_bytes = w * 2;
        else if (tile.siz == 1) row_bytes = w;
        else if (tile.siz == 0) row_bytes = (w + 1) / 2;
        else row_bytes = w * 4;
    }

    if (tile.fmt == 0 && tile.siz == 2) { // RGBA16 (RGBA5551)
        uint32_t idx = (base_bytes + v * row_bytes + u * 2) & 0xFFEu;
        uint16_t px = (uint16_t)((g_tmem[idx] << 8) | g_tmem[idx + 1]);
        r = (uint8_t)(((px >> 11) & 0x1F) * 255 / 31);
        g = (uint8_t)(((px >> 6)  & 0x1F) * 255 / 31);
        b = (uint8_t)(((px >> 1)  & 0x1F) * 255 / 31);
        a = (px & 1) ? 255 : 0;
    } else if (tile.fmt == 0 && tile.siz == 3) { // RGBA32
        uint32_t idx = (base_bytes + v * row_bytes + u * 4) & 0xFFCu;
        r = g_tmem[idx];
        g = g_tmem[idx + 1];
        b = g_tmem[idx + 2];
        a = g_tmem[idx + 3];
    } else if (tile.fmt == 2 && tile.siz == 1) { // CI8 (8-bit paletted)
        uint32_t idx = (base_bytes + v * row_bytes + u) & 0xFFFu;
        uint8_t ci = g_tmem[idx];
        uint16_t c = g_tlut[ci];
        if (!g_tlut_loaded) {
            r = g = b = ci; a = (ci != 0) ? 255 : 0;
        } else {
            r = (uint8_t)(((c >> 11) & 0x1F) * 255 / 31);
            g = (uint8_t)(((c >> 6)  & 0x1F) * 255 / 31);
            b = (uint8_t)(((c >> 1)  & 0x1F) * 255 / 31);
            a = (c & 1) ? 255 : 0;
        }
    } else if (tile.fmt == 2 && tile.siz == 0) { // CI4 (4-bit paletted)
        uint32_t idx = (base_bytes + v * row_bytes + (u >> 1)) & 0xFFFu;
        uint8_t byte_val = g_tmem[idx];
        uint8_t ci = (u & 1) ? (byte_val & 0x0F) : (byte_val >> 4);
        uint16_t c = g_tlut[(tile.pal * 16 + ci) & 0xFF];
        if (!g_tlut_loaded) {
            r = g = b = ci * 17; a = (ci != 0) ? 255 : 0;
        } else {
            r = (uint8_t)(((c >> 11) & 0x1F) * 255 / 31);
            g = (uint8_t)(((c >> 6)  & 0x1F) * 255 / 31);
            b = (uint8_t)(((c >> 1)  & 0x1F) * 255 / 31);
            a = (c & 1) ? 255 : 0;
        }
    } else if (tile.fmt == 3 && tile.siz == 2) { // IA16 (8-bit I, 8-bit A)
        uint32_t idx = (base_bytes + v * row_bytes + u * 2) & 0xFFEu;
        r = g = b = g_tmem[idx];
        a = g_tmem[idx + 1];
    } else if (tile.fmt == 3 && tile.siz == 1) { // IA8 (4-bit I, 4-bit A)
        uint32_t idx = (base_bytes + v * row_bytes + u) & 0xFFFu;
        uint8_t b_val = g_tmem[idx];
        r = g = b = (uint8_t)(((b_val >> 4) & 0x0F) * 17);
        a = (uint8_t)((b_val & 0x0F) * 17);
    } else if (tile.fmt == 3 && tile.siz == 0) { // IA4 (3-bit I, 1-bit A)
        uint32_t idx = (base_bytes + v * row_bytes + (u >> 1)) & 0xFFFu;
        uint8_t b_val = g_tmem[idx];
        uint8_t nib = (u & 1) ? (b_val & 0x0F) : (b_val >> 4);
        r = g = b = (uint8_t)(((nib >> 1) & 0x07) * 255 / 7);
        a = (nib & 1) ? 255 : 0;
    } else if (tile.fmt == 4 && tile.siz == 1) { // I8
        uint32_t idx = (base_bytes + v * row_bytes + u) & 0xFFFu;
        r = g = b = a = g_tmem[idx];
    } else if (tile.fmt == 4 && tile.siz == 0) { // I4
        uint32_t idx = (base_bytes + v * row_bytes + (u >> 1)) & 0xFFFu;
        uint8_t b_val = g_tmem[idx];
        uint8_t nib = (u & 1) ? (b_val & 0x0F) : (b_val >> 4);
        r = g = b = a = (uint8_t)(nib * 17);
    } else { // Fallback RGBA16
        uint32_t idx = (base_bytes + v * row_bytes + u * 2) & 0xFFEu;
        uint16_t px = (uint16_t)((g_tmem[idx] << 8) | g_tmem[idx + 1]);
        r = (uint8_t)(((px >> 11) & 0x1F) * 255 / 31);
        g = (uint8_t)(((px >> 6)  & 0x1F) * 255 / 31);
        b = (uint8_t)(((px >> 1)  & 0x1F) * 255 / 31);
        a = (px & 1) ? 255 : 0;
    }
}

static inline void eval_cc_rgb(uint8_t sel, bool is_c, bool is_d,
                               int comb_r, int comb_g, int comb_b, int comb_a,
                               uint8_t tr, uint8_t tg, uint8_t tb, uint8_t ta,
                               uint8_t sr, uint8_t sg, uint8_t sb, uint8_t sa,
                               int& or_v, int& og_v, int& ob_v) {
    switch (sel) {
        case 0: or_v = comb_r; og_v = comb_g; ob_v = comb_b; return;
        case 1: case 2: or_v = tr; og_v = tg; ob_v = tb; return;
        case 3: or_v = g_prim_r; og_v = g_prim_g; ob_v = g_prim_b; return;
        case 4: or_v = sr; og_v = sg; ob_v = sb; return;
        case 5: or_v = g_env_r; og_v = g_env_g; ob_v = g_env_b; return;
        case 6: or_v = og_v = ob_v = 255; return;
    default: break;
    }
    if (is_c) {
        switch (sel) {
            case 7: or_v = og_v = ob_v = comb_a; return;
            case 8: case 9: or_v = og_v = ob_v = ta; return;
            case 10: or_v = og_v = ob_v = g_prim_a; return;
            case 11: or_v = og_v = ob_v = sa; return;
            case 12: or_v = og_v = ob_v = g_env_a; return;
    default: break;
        }
    }
    (void)is_d;
    or_v = og_v = ob_v = 0;
}

static inline int eval_cc_alpha(uint8_t sel, bool is_c, int comb_a, uint8_t ta, uint8_t sa) {
    switch (sel & 7) {
        case 0: return is_c ? 255 : comb_a;
        case 1: case 2: return ta;
        case 3: return g_prim_a;
        case 4: return sa;
        case 5: return g_env_a;
        case 6: return 255;
    default: return 0;
    }
}

static int g_audit_frame = 0;
// Diagnostic: render clipped polygons in magenta, without removing them.
// This only annotates pixels that the current rasterizer would otherwise draw.
static bool g_dbg_current_tri_clipped = false;
static const bool g_dbg_highlight_clipped = std::getenv("CRUISN_HIGHLIGHT_CLIPPED") != nullptr;
// Diagnostic: distinguish triangles requiring clipping from the direct fast path.
static const bool g_dbg_color_tri_paths = std::getenv("CRUISN_COLOR_TRI_PATHS") != nullptr;
static int g_dl_frame_idx = 0;
static int g_frame_3d_cnt = 0;
static int g_frame_close3d_cnt = 0;
// Counts triangles whose render mode requests Z updates but not Z comparisons.
// These are common in the supplied Cruis'n bridge logs and were mishandled before this probe.
static int g_probe_zupdate_no_zcompare = 0;
static int g_probe_mtx_this_frame = 0;
// Read-only bridge-render audit. The switch is OFF by default and does not
// change matrix addresses, matrix decoding, vertices, or raster decisions.
static const bool g_bridge_render_trace_enabled = std::getenv("CRUISN_BRIDGE_RENDER_TRACE") != nullptr;
static bool g_bridge_render_sample = false;
static unsigned g_bridge_render_mtx_count = 0, g_bridge_render_vtx_count = 0;
static unsigned g_bridge_render_tri_count[2] = {0, 0};
static unsigned g_bridge_render_tri_clip[2] = {0, 0};
// Extra read-only counters: distinguish geometry submitted, rejected by
// homogeneous clipping, and accepted by the rasterizer's screen/cull tests.
static unsigned g_bridge_render_fast[2] = {0, 0};
static unsigned g_bridge_render_clip_rejected[2] = {0, 0};
static unsigned g_bridge_render_clip_kept[2] = {0, 0};
static unsigned g_bridge_render_screen_tri[2] = {0, 0};
static uint32_t g_bridge_last_matrix_pc = 0;
static uint32_t g_bridge_vtx_matrix_pc[32] = {};
static uint32_t g_bridge_vtx_source_pc[32] = {};
static uint32_t g_bridge_vtx_source_addr[32] = {};

// Bridge scene selection audit. Unlike the earlier two-texture probe, this
// follows ALL texture/material IDs used by track display-list commands.
// Disabled by default, read-only, and independent of BRIDGE_RENDER_TRACE.
static const bool g_bridge_scene_audit_enabled =
    std::getenv("CRUISN_BRIDGE_SCENE_AUDIT") != nullptr;
static bool g_bridge_scene_active = false;
static constexpr int k_bridge_scene_material_cap = 64;
static constexpr int k_bridge_scene_dl_cap = 48;
static constexpr int k_bridge_scene_points = 7;
static constexpr int g_bridge_scene_xy[k_bridge_scene_points][2] = {
    {160,130}, {160,140}, {160,150}, {160,160}, {160,170}, {120,140}, {200,140}
};
struct BridgeSceneMaterial {
    uint32_t texture = 0, first_pc = 0, last_pc = 0;
    unsigned submitted = 0, all_behind = 0, mixed_w = 0, all_front = 0;
    unsigned raster_ready = 0;
    unsigned point_covered[k_bridge_scene_points] = {};
};
struct BridgeSceneDL {
    uint32_t caller_pc = 0, target_pc = 0;
    unsigned calls = 0;
    int depth = 0;
};
static BridgeSceneMaterial g_bridge_scene_mats[k_bridge_scene_material_cap];
static BridgeSceneDL g_bridge_scene_dls[k_bridge_scene_dl_cap];
static int g_bridge_scene_mat_used = 0, g_bridge_scene_dl_used = 0;
static unsigned g_bridge_scene_mat_overflow = 0, g_bridge_scene_dl_overflow = 0;
static unsigned g_bridge_scene_track_tri_total = 0, g_bridge_scene_track_dl_total = 0;

// Read-only per-root-call audit: link track submissions back to the dynamic
// root display-list command and to the active transform at invocation time.
static constexpr int k_bridge_root_max = 128;
struct BridgeRootInstance {
    uint32_t caller = 0, target = 0;
    unsigned total = 0, road = 0, structure = 0, other = 0;
    unsigned roadBehind = 0, roadMixed = 0, roadFront = 0;
    unsigned rasterRoad = 0, rasterStructure = 0, rasterOther = 0;
    unsigned coverRoad140 = 0, coverAny140 = 0;
    uint32_t firstRoadTriPC = 0, firstRoadVtxPC = 0;
    float firstRoadW = 0, firstRoadX = 0, firstRoadY = 0;
    float mvpRow3[4] = {};
};
static BridgeRootInstance g_bridge_roots[k_bridge_root_max];
static int g_bridge_root_count = 0, g_bridge_root_current = -1;
static unsigned g_bridge_root_overflow = 0;
// Full-source bridge geometry snapshot. Unlike the earlier material audit,
// this includes *every* submitted triangle, regardless of its source command
// address or active texture. It is diagnostic-only and disabled by default.
static const bool g_bridge_source_enabled =
    std::getenv("CRUISN_BRIDGE_SOURCE_SNAPSHOT") != nullptr;
// Dump the source frame's raw RDRAM once per selected stage for repeatable
// offline DL/vertex/matrix analysis. This does not modify the game memory.
static const bool g_bridge_ram_dump_enabled =
    std::getenv("CRUISN_BRIDGE_RAM_DUMP") != nullptr;
static bool g_bridge_source_active = false;
static bool g_bridge_source_done[2] = {false, false};
static int g_bridge_source_stage = -1;
static unsigned g_bridge_source_tri_count = 0, g_bridge_source_tri_printed = 0;
static uint32_t g_bridge_source_last_mtx_pc = 0, g_bridge_source_last_mtx_addr = 0;
static uint32_t g_bridge_source_vertex_addr[32] = {};
static uint32_t g_bridge_source_vertex_mtx_pc[32] = {};

static int bridge_root_begin(uint32_t caller, uint32_t target) {
    if (!g_bridge_scene_active || target < 0x000C0000u || target >= 0x000E0000u)
        return -1;
    if (g_bridge_root_count >= k_bridge_root_max) {
        ++g_bridge_root_overflow;
        return -1;
    }
    const int i = g_bridge_root_count++;
    BridgeRootInstance &r = g_bridge_roots[i];
    r = BridgeRootInstance{};
    r.caller = caller;
    r.target = target;
    for (int c = 0; c < 4; ++c) r.mvpRow3[c] = g_mvp_mtx[3][c];
    return i;
}
static BridgeRootInstance* bridge_root_active() {
    if (!g_bridge_scene_active || g_bridge_root_current < 0 ||
        g_bridge_root_current >= g_bridge_root_count) return nullptr;
    return &g_bridge_roots[g_bridge_root_current];
}

static BridgeSceneMaterial* bridge_scene_material(uint32_t cmd_pc) {
    // 0x0C.../0x0D... were the track lists in the supplied race logs.
    // They also include non-road objects; texture IDs remain observational.
    if (!g_bridge_scene_active || cmd_pc < 0x000C0000u || cmd_pc >= 0x000E0000u)
        return nullptr;
    for (int i = 0; i < g_bridge_scene_mat_used; ++i) {
        if (g_bridge_scene_mats[i].texture == g_timg_addr)
            return &g_bridge_scene_mats[i];
    }
    if (g_bridge_scene_mat_used >= k_bridge_scene_material_cap) {
        ++g_bridge_scene_mat_overflow;
        return nullptr;
    }
    BridgeSceneMaterial& m = g_bridge_scene_mats[g_bridge_scene_mat_used++];
    m = BridgeSceneMaterial{};
    m.texture = g_timg_addr;
    return &m;
}
static void bridge_scene_track_dl(uint32_t caller_pc, uint32_t target_pc, int depth) {
    if (!g_bridge_scene_active || target_pc < 0x000C0000u || target_pc >= 0x000E0000u)
        return;
    ++g_bridge_scene_track_dl_total;
    for (int i = 0; i < g_bridge_scene_dl_used; ++i) {
        BridgeSceneDL& d = g_bridge_scene_dls[i];
        if (d.caller_pc == caller_pc && d.target_pc == target_pc) {
            ++d.calls;
            return;
        }
    }
    if (g_bridge_scene_dl_used >= k_bridge_scene_dl_cap) {
        ++g_bridge_scene_dl_overflow;
        return;
    }
    BridgeSceneDL& d = g_bridge_scene_dls[g_bridge_scene_dl_used++];
    d.caller_pc = caller_pc;
    d.target_pc = target_pc;
    d.calls = 1;
    d.depth = depth;
}
static float g_frame_min_w = 1e9f;
static float g_frame_max_w = 0.0f;
static uint32_t g_cur_state_cb = 0;
static uint32_t g_cur_seg = 0;

// Sparse pixel provenance probe. Nothing changes unless CRUISN_PIXEL_TRACE is set.
// Coordinates are native N64 framebuffer coordinates (320x240), NOT SDL window pixels.
static const bool g_pxtrace_enabled = std::getenv("CRUISN_PIXEL_TRACE") != nullptr;
static const int g_pxtrace_every = []() {
    const char* env = std::getenv("CRUISN_PIXEL_EVERY");
    const int requested = env ? std::atoi(env) : 30;
    return std::clamp(requested, 5, 240);
}();
static constexpr int g_pxtrace_xy[][2] = {
    {160,100}, {160,120}, {160,140}, {160,160}, {160,185}, {160,210},
    {112,140}, {208,140}, {112,165}, {208,165}, {80,118}, {240,118}
};
static constexpr int g_pxtrace_n = sizeof(g_pxtrace_xy) / sizeof(g_pxtrace_xy[0]);
static constexpr int g_pxtrace_history = 3;

struct PxTraceHit {
    uint8_t kind = 0; // 1=tri, 2=copy-tri, 3=texture rectangle, 4=fill rectangle
    bool clipped = false;
    int fan = 0, indices[3] = {-1,-1,-1};
    uint32_t cmd = 0, timg = 0, cimg = 0, geom = 0, other_l = 0;
    int tile = 0, fmt = 0, siz = 0, line = 0, masks = 0, maskt = 0, cms = 0, cmt = 0;
    uint16_t pixel = 0;
    int alpha = 0, tex_a = 0;
    float z = 0, old_z = 0, new_z = 0;
    RspVtx source[3] = {}, rendered[3] = {};
};
struct PxTraceSample {
    uint32_t covered = 0, z_reject = 0, alpha_reject = 0, writes = 0;
    PxTraceHit latest[g_pxtrace_history] = {};
};
static PxTraceSample g_pxtrace_samples[g_pxtrace_n];
static uint8_t g_pxtrace_lookup[320 * 240] = {}; // zero = not sampled, otherwise index+1
static bool g_pxtrace_active = false, g_pxtrace_lookup_ready = false;
static int g_pxtrace_frame = -1;
static uint32_t g_pxtrace_frame_fb = 0;
static uint32_t g_pxtrace_cmd_pc = 0;

// Count submitted road/deck and grey-structure triangles without modifying graphics.
// The screen-space bounds below are only a coarse diagnostic, not raster coverage.
static const bool g_road_emit_enabled = std::getenv("CRUISN_ROAD_EMIT_TRACE") != nullptr;
// Read-only race simulation telemetry. Disabled unless explicitly requested.
static const bool g_racesim_trace_enabled = std::getenv("CRUISN_RACESIM_TRACE") != nullptr;
// Capture raw course-entry fields only around the reproducible bridge failure.
static const bool g_course_window_trace_enabled = std::getenv("CRUISN_COURSE_WINDOW_TRACE") != nullptr;
struct RoadEmitSummary {
    int triangles = 0, all_w_positive = 0, any_w_nonpositive = 0;
    int bbox_left = 0, bbox_center = 0, bbox_right = 0, near_w = 0;
    uint32_t first_pc = 0, last_pc = 0;
    float min_w = 1e30f, max_w = -1e30f;
};
static RoadEmitSummary g_road_emit[2]; // index 0=0x2928E0 road, 1=0x239330 structure

static inline void road_emit_record(int i0, int i1, int i2) {
    if (!g_road_emit_enabled || g_cur_seg != 2) return;
    const int id = (g_timg_addr == 0x2928E0u) ? 0 :
                   (g_timg_addr == 0x239330u) ? 1 : -1;
    if (id < 0) return;
    RoadEmitSummary& a = g_road_emit[id];
    const RspVtx& v0 = g_rsp_vtx[i0];
    const RspVtx& v1 = g_rsp_vtx[i1];
    const RspVtx& v2 = g_rsp_vtx[i2];
    if (a.triangles == 0) a.first_pc = g_pxtrace_cmd_pc;
    a.last_pc = g_pxtrace_cmd_pc;
    ++a.triangles;
    const float lo = std::min({v0.w, v1.w, v2.w});
    const float hi = std::max({v0.w, v1.w, v2.w});
    a.min_w = std::min(a.min_w, lo);
    a.max_w = std::max(a.max_w, hi);
    if (lo <= 0.0f) ++a.any_w_nonpositive;
    else ++a.all_w_positive;
    if (lo > 0.0f && lo < 50.0f) ++a.near_w;
    // Only interpret screen coordinates if all three source vertices have positive W.
    if (lo > 0.0f) {
        const float min_x = std::min({v0.sx, v1.sx, v2.sx});
        const float max_x = std::max({v0.sx, v1.sx, v2.sx});
        const float min_y = std::min({v0.sy, v1.sy, v2.sy});
        const float max_y = std::max({v0.sy, v1.sy, v2.sy});
        if (min_y <= 140.0f && max_y >= 140.0f) {
            if (min_x <= 112.0f && max_x >= 112.0f) ++a.bbox_left;
            if (min_x <= 160.0f && max_x >= 160.0f) ++a.bbox_center;
            if (min_x <= 208.0f && max_x >= 208.0f) ++a.bbox_right;
        }
    }
}
static int g_pxtrace_src_indices[3] = {-1,-1,-1};
static RspVtx g_pxtrace_source[3] = {};
static int g_pxtrace_fan = 0;

static inline void pxtrace_add_hit(int pidx, const PxTraceHit& hit) {
    if (!g_pxtrace_active) return;
    const unsigned id = g_pxtrace_lookup[pidx];
    if (!id) return;
    PxTraceSample& sample = g_pxtrace_samples[id-1];
    sample.latest[sample.writes % g_pxtrace_history] = hit;
    ++sample.writes;
}

static inline void pxtrace_record_triangle(int pidx, int tile_idx,
    const RspVtx& a, const RspVtx& b, const RspVtx& c,
    float z, float old_z, uint16_t pixel, int alpha, int tex_alpha, bool copy_mode) {
    if (!g_pxtrace_active || !g_pxtrace_lookup[pidx]) return;
    PxTraceHit hit;
    hit.kind = copy_mode ? 2 : 1;
    hit.clipped = g_dbg_current_tri_clipped;
    hit.fan = g_pxtrace_fan;
    hit.cmd = g_pxtrace_cmd_pc;
    hit.timg = g_timg_addr; hit.cimg = g_cimg_addr;
    hit.geom = g_geometry_mode; hit.other_l = g_othermode_l;
    hit.tile = tile_idx & 7;
    const RspTile& t = g_tiles[hit.tile];
    hit.fmt = t.fmt; hit.siz = t.siz; hit.line = t.line;
    hit.masks = t.masks; hit.maskt = t.maskt; hit.cms = t.cms; hit.cmt = t.cmt;
    hit.pixel = pixel; hit.alpha = alpha; hit.tex_a = tex_alpha;
    hit.z = z; hit.old_z = old_z; hit.new_z = g_zbuf[pidx];
    const RspVtx out[3] = {a,b,c};
    for (int i = 0; i < 3; ++i) {
        hit.indices[i] = g_pxtrace_src_indices[i];
        hit.source[i] = g_pxtrace_source[i];
        hit.rendered[i] = out[i];
    }
    pxtrace_add_hit(pidx, hit);
}

static inline void pxtrace_record_primitive(int pidx, uint8_t kind, uint16_t pixel) {
    if (!g_pxtrace_active || !g_pxtrace_lookup[pidx]) return;
    PxTraceHit hit;
    hit.kind = kind;
    hit.cmd = g_pxtrace_cmd_pc;
    hit.cimg = g_cimg_addr;
    hit.timg = g_timg_addr;
    hit.pixel = pixel;
    pxtrace_add_hit(pidx, hit);
}

static void pxtrace_finish_frame() {
    if (g_pxtrace_frame < 0) return;
    uint8_t* rdram = g_rdram->data(); // MEM_HU expects a local variable named rdram.
    printf("[PxTrace F%d] race sample: 320x240 framebuffer, stride=%d, fb=0x%06X\n",
           g_pxtrace_frame, g_pxtrace_every, g_pxtrace_frame_fb);
    for (int i = 0; i < g_pxtrace_n; ++i) {
        const PxTraceSample& sample = g_pxtrace_samples[i];
        const int x = g_pxtrace_xy[i][0], y = g_pxtrace_xy[i][1];
        const uint32_t phys = g_pxtrace_frame_fb + 2u * (uint32_t)(y * 320 + x);
        const uint16_t actual = (uint16_t)MEM_HU(0, E9_BIND_AE056E11E2EC996FFA95 | phys);
        printf("[PxSample F%d xy=%d,%d] covered=%u zfail=%u afail=%u writes=%u final565=%04X\n",
               g_pxtrace_frame, x, y, sample.covered, sample.z_reject,
               sample.alpha_reject, sample.writes, actual);
        const uint32_t count = std::min(sample.writes, (uint32_t)g_pxtrace_history);
        for (uint32_t j = 0; j < count; ++j) {
            const uint32_t hit_no = sample.writes - count + j;
            const PxTraceHit& hit = sample.latest[hit_no % g_pxtrace_history];
            const char* kind = hit.kind == 1 ? "TRI" : hit.kind == 2 ? "COPYTRI" :
                               hit.kind == 3 ? "TEXRECT" : "FILLRECT";
            printf("  [PxWriter F%d xy=%d,%d #%u/%u] kind=%s path=%s pc=0x%06X "
                   "idx=(%d,%d,%d) fan=%d tex=0x%06X tile=%d fmt=%d siz=%d "
                   "line=%d mask=(%d,%d) cm=(%d,%d) geom=%08X omL=%08X "
                   "z=%.5f zBefore=%.5f zAfter=%.5f out565=%04X a=%d ta=%d cimg=%06X\n",
                   g_pxtrace_frame, x, y, hit_no+1, sample.writes, kind,
                   hit.clipped ? "clipped" : "direct", hit.cmd,
                   hit.indices[0], hit.indices[1], hit.indices[2], hit.fan,
                   hit.timg, hit.tile, hit.fmt, hit.siz, hit.line,
                   hit.masks, hit.maskt, hit.cms, hit.cmt, hit.geom, hit.other_l,
                   hit.z, hit.old_z, hit.new_z, hit.pixel, hit.alpha, hit.tex_a, hit.cimg);
            if (hit.kind == 1 || hit.kind == 2) {
                const RspVtx* s = hit.source;
                const RspVtx* r = hit.rendered;
                printf("  [PxVertices F%d xy=%d,%d #%u] "
                       "src_sxyw=(%.1f,%.1f,%.2f)|(%.1f,%.1f,%.2f)|(%.1f,%.1f,%.2f) "
                       "src_xyzw=(%.2f,%.2f,%.2f,%.2f)|(%.2f,%.2f,%.2f,%.2f)|(%.2f,%.2f,%.2f,%.2f) "
                       "out_sxyw=(%.1f,%.1f,%.2f)|(%.1f,%.1f,%.2f)|(%.1f,%.1f,%.2f)\n",
                       g_pxtrace_frame, x, y, hit_no+1,
                       s[0].sx,s[0].sy,s[0].w, s[1].sx,s[1].sy,s[1].w, s[2].sx,s[2].sy,s[2].w,
                       s[0].x,s[0].y,s[0].z,s[0].w,
                       s[1].x,s[1].y,s[1].z,s[1].w,
                       s[2].x,s[2].y,s[2].z,s[2].w,
                       r[0].sx,r[0].sy,r[0].w, r[1].sx,r[1].sy,r[1].w, r[2].sx,r[2].sy,r[2].w);
            }
        }
    }
    fflush(stdout);
    g_pxtrace_frame = -1;
    g_pxtrace_active = false;
}

static void pxtrace_begin_frame() {
    if (!g_pxtrace_enabled) return;
    if (!g_pxtrace_lookup_ready) {
        for (int i = 0; i < g_pxtrace_n; ++i) {
            const int x = g_pxtrace_xy[i][0], y = g_pxtrace_xy[i][1];
            g_pxtrace_lookup[y * 320 + x] = (uint8_t)(i + 1);
        }
        g_pxtrace_lookup_ready = true;
        printf("[PxTrace] enabled: %d points in native 320x240 coordinates, every %d race frames\n",
               g_pxtrace_n, g_pxtrace_every);
    }
    g_pxtrace_active = (g_cur_seg == 2 && g_dl_frame_idx % g_pxtrace_every == 0);
    if (!g_pxtrace_active) return;
    g_pxtrace_frame = g_dl_frame_idx;
    g_pxtrace_frame_fb = g_cimg_addr;
    for (int i = 0; i < g_pxtrace_n; ++i) g_pxtrace_samples[i] = PxTraceSample{};
}

template<class... Args> static int renderTrace19(const char *format, Args... args){
 return diagnostics19 ? std::printf(format,args...) : 0;
}
static void emit_gpu_tri(const RspVtx& v0, const RspVtx& v1, const RspVtx& v2, int tile_idx, bool use_3d_mvp) {
    ++y3_tri;
    const qol::Settings cfg = qol::g_settings;

    bool cull_front = (g_geometry_mode & 0x00001000u) != 0;
    bool cull_back  = (g_geometry_mode & 0x00002000u) != 0;
    if (cull_front && cull_back) return;

    const bool z_cmp = (g_othermode_l & 0x00000010u) != 0;
    const bool z_upd = (g_othermode_l & 0x00000020u) != 0;
    uint32_t cycle_type = (g_othermode_h >> 20) & 3u;
    bool two_cycle = (cycle_type == 1u);
    bool copy_mode = (cycle_type == 3u);
    bool fog_enabled   = (g_geometry_mode & 0x00010000u) != 0;
    uint32_t zmode     = (g_othermode_l >> 10) & 0x3u;
    bool alpha_cutout  = ((g_othermode_l & 0x0003u) != 0) || ((g_othermode_l & 0x1000u) != 0);
    bool alpha_cvg_sel = (g_othermode_l & 0x2000u) != 0;
    bool cvg_x_alpha   = (g_othermode_l & 0x1000u) != 0;
    bool is_xlu_blend  = (zmode == 2u) || (((g_othermode_l >> 18) & 0x3u) == 0u);

    const RspTile& tile = g_tiles[tile_idx & 7];
    float uls_f = tile.uls / 4.0f;
    float ult_f = tile.ult / 4.0f;
    float shift_s = 1.0f, shift_t = 1.0f;
    if (tile.shifts > 0 && tile.shifts <= 10) shift_s = 1.0f / (float)(1 << tile.shifts);
    else if (tile.shifts > 10) shift_s = (float)(1 << (16 - tile.shifts));
    if (tile.shiftt > 0 && tile.shiftt <= 10) shift_t = 1.0f / (float)(1 << tile.shiftt);
    else if (tile.shiftt > 10) shift_t = (float)(1 << (16 - tile.shiftt));

    glr::DrawCmd cmd{};
    const bool use_clip_4d = (!use_3d_mvp) && (v0.w > 0.05f && v1.w > 0.05f && v2.w > 0.05f);
    cmd.mvp_idx = use_3d_mvp ? v0.mvp_idx : (use_clip_4d ? -2 : -1);
    cmd.vp_tx = g_vp_trans[0]; cmd.vp_ty = g_vp_trans[1];
    cmd.vp_sx = g_vp_scale[0]; cmd.vp_sy = g_vp_scale[1];

    bool is_persp = false;
    if (use_3d_mvp && v0.mvp_idx >= 0 && v0.mvp_idx < (int32_t)glr::g_bridge.working->mvps.size()) {
        is_persp = glr::g_bridge.working->mvps[(size_t)v0.mvp_idx].is_perspective;
    } else {
        is_persp = g_is_perspective_proj || (std::max({v0.w, v1.w, v2.w}) > 1.5f);
    }

    if (is_persp) {
        glr::g_bridge.frame_has_3d_persp = true;
        cmd.space_mode = glr::SPACE_3D_PERSP;
    } else if (!glr::g_bridge.frame_has_3d_persp) {
        cmd.space_mode = glr::SPACE_2D_FILL;
    } else {
        float mn_x = std::min({v0.sx, v1.sx, v2.sx});
        float mx_x = std::max({v0.sx, v1.sx, v2.sx});
        cmd.space_mode = (mn_x <= 16.0f && mx_x >= 304.0f) ? glr::SPACE_2D_FILL : glr::SPACE_2D_HUD;
    }

    const bool any_cc_tex = g_cc_uses_tex || copy_mode
        || (g_cc_Aa0 == 1 || g_cc_Aa0 == 2 || g_cc_Ab0 == 1 || g_cc_Ab0 == 2 || g_cc_Ac0 == 1 || g_cc_Ac0 == 2 || g_cc_Ad0 == 1 || g_cc_Ad0 == 2)
        || (two_cycle && (g_cc_a1 == 1 || g_cc_a1 == 2 || g_cc_b1 == 1 || g_cc_b1 == 2 ||
                          g_cc_c1 == 1 || g_cc_c1 == 2 || g_cc_c1 == 8 || g_cc_c1 == 9 ||
                          g_cc_d1 == 1 || g_cc_d1 == 2 ||
                          g_cc_Aa1 == 1 || g_cc_Aa1 == 2 || g_cc_Ab1 == 1 || g_cc_Ab1 == 2 ||
                          g_cc_Ac1 == 1 || g_cc_Ac1 == 2 || g_cc_Ad1 == 1 || g_cc_Ad1 == 2));
    if (any_cc_tex) {
        int tw = (tile.lrs >= tile.uls) ? (((tile.lrs - tile.uls) >> 2) + 1) : ((tile.masks > 0) ? (1 << tile.masks) : 32);
        int th = (tile.lrt >= tile.ult) ? (((tile.lrt - tile.ult) >> 2) + 1) : ((tile.maskt > 0) ? (1 << tile.maskt) : 32);
        if (tw <= 0) tw = (tile.masks > 0) ? (1 << tile.masks) : 32;
        if (th <= 0) th = (tile.maskt > 0) ? (1 << tile.maskt) : 32;
        const hd::CachedTex& ctex = hd::g_tex_cache.fetch(
            tile, tw, th, g_tmem, g_tlut, g_tlut_loaded, cfg,
            [&](int u, int v, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
                sample_tmem_texel_rgba(tile, u, v, r, g, b, a);
            });
        cmd.tex_hash = ctex.hash;
        cmd.tex_w = ctex.w;
        cmd.tex_h = ctex.h;
        cmd.tex_scale = ctex.scale;
        cmd.use_tex = 1;
        cmd.is_cutout = ctex.is_cutout ? 1 : 0;
        if (use_3d_mvp && v0.mvp_idx >= 0 && v0.mvp_idx < (int32_t)glr::g_bridge.working->mvps.size()) {
            auto& me_ref = glr::g_bridge.working->mvps[(size_t)v0.mvp_idx];
            if (me_ref.tex_hash == 0) me_ref.tex_hash = ctex.hash;
        }
    }

    cmd.cms = tile.cms; cmd.cmt = tile.cmt; cmd.masks = tile.masks; cmd.maskt = tile.maskt;
    cmd.sc_ulx = g_scissor_ulx; cmd.sc_uly = g_scissor_uly;
    cmd.sc_lrx = g_scissor_lrx; cmd.sc_lry = g_scissor_lry;

    cmd.cc_a0 = g_cc_a0; cmd.cc_b0 = g_cc_b0; cmd.cc_c0 = g_cc_c0; cmd.cc_d0 = g_cc_d0;
    cmd.cc_Aa0 = g_cc_Aa0; cmd.cc_Ab0 = g_cc_Ab0; cmd.cc_Ac0 = g_cc_Ac0; cmd.cc_Ad0 = g_cc_Ad0;
    cmd.cc_a1 = g_cc_a1; cmd.cc_b1 = g_cc_b1; cmd.cc_c1 = g_cc_c1; cmd.cc_d1 = g_cc_d1;
    cmd.cc_Aa1 = g_cc_Aa1; cmd.cc_Ab1 = g_cc_Ab1; cmd.cc_Ac1 = g_cc_Ac1; cmd.cc_Ad1 = g_cc_Ad1;

    cmd.prim[0] = g_prim_r / 255.0f; cmd.prim[1] = g_prim_g / 255.0f;
    cmd.prim[2] = g_prim_b / 255.0f; cmd.prim[3] = g_prim_a / 255.0f;
    cmd.env[0]  = g_env_r  / 255.0f; cmd.env[1]  = g_env_g  / 255.0f;
    cmd.env[2]  = g_env_b  / 255.0f; cmd.env[3]  = g_env_a  / 255.0f;
    cmd.fog[0]  = g_fog_r  / 255.0f; cmd.fog[1]  = g_fog_g  / 255.0f;
    cmd.fog[2]  = g_fog_b  / 255.0f; cmd.fog[3]  = g_fog_a  / 255.0f;

    cmd.two_cycle = two_cycle ? 1 : 0;
    cmd.copy_mode = copy_mode ? 1 : 0;
    cmd.fog_enabled = (fog_enabled && g_fog_params_set) ? 1 : 0;
    cmd.z_cmp = z_cmp ? 1 : 0;
    cmd.z_upd = z_upd ? 1 : 0;
    cmd.zmode = (uint8_t)zmode;
    cmd.cull_mode = cull_back ? 1 : (cull_front ? 2 : 0);
    cmd.alpha_cutout = alpha_cutout ? 1 : 0;
    cmd.alpha_cvg_sel = alpha_cvg_sel ? 1 : 0;
    cmd.cvg_x_alpha = cvg_x_alpha ? 1 : 0;
    // True N64 translucency is zmode == 2 (ZMODE_XLU), NOT bits 18..19 == 0 (which is normal opaque mode!)
    cmd.is_xlu_blend = (zmode == 2u) ? 1 : 0;

    auto mk_v = [&](const RspVtx& v) -> glr::GlVertex {
        glr::GlVertex gv{};
        if (use_3d_mvp) {
            gv.x = v.ox; gv.y = v.oy; gv.z = v.oz; gv.w = 1.0f;
        } else if (use_clip_4d) {
            gv.x = v.x; gv.y = v.y; gv.z = v.z; gv.w = v.w;
        } else {
            gv.x = v.sx; gv.y = v.sy; gv.z = v.sz; gv.w = 1.0f;
        }
        gv.u = v.s * shift_s - uls_f;
        gv.v = v.t * shift_t - ult_f;
        gv.r = v.r / 255.0f;
        gv.g = v.g / 255.0f;
        gv.b = v.b / 255.0f;
        gv.a = v.a / 255.0f;
        return gv;
    };
    glr::g_bridge.working->push_tri(cmd, mk_v(v0), mk_v(v1), mk_v(v2));
}

static void rasterize_screen_tri(const RspVtx& v0, const RspVtx& v1, const RspVtx& v2, int tile_idx) {
    emit_gpu_tri(v0, v1, v2, tile_idx, false);
}

static inline RspVtx lerp_rsp_vtx(const RspVtx& a, const RspVtx& b, float t) {
    RspVtx out;
    out.x = a.x + t * (b.x - a.x);
    out.y = a.y + t * (b.y - a.y);
    out.z = a.z + t * (b.z - a.z);
    out.w = a.w + t * (b.w - a.w);
    float cw = std::max(out.w, 0.1f);
    out.sx = g_vp_trans[0] + (out.x / cw) * g_vp_scale[0];
    out.sy = g_vp_trans[1] - (out.y / cw) * g_vp_scale[1];
    out.sz = g_vp_trans[2] + (out.z / cw) * g_vp_scale[2];
    out.s = a.s + t * (b.s - a.s);
    out.t = a.t + t * (b.t - a.t);
    out.r = (uint8_t)std::clamp((int)(a.r + t * ((int)b.r - (int)a.r)), 0, 255);
    out.g = (uint8_t)std::clamp((int)(a.g + t * ((int)b.g - (int)a.g)), 0, 255);
    out.b = (uint8_t)std::clamp((int)(a.b + t * ((int)b.b - (int)a.b)), 0, 255);
    out.a = (uint8_t)std::clamp((int)(a.a + t * ((int)b.a - (int)a.a)), 0, 255);
    return out;
}

static inline float clip_plane_dist(const RspVtx& v, int plane) {
    switch (plane) {
        case 0: return v.w - 1.0f;          // Near plane (w >= 1.0)
        case 1: return v.x + 2.0f * v.w;    // Left guardband
        case 2: return 2.0f * v.w - v.x;    // Right guardband
        case 3: return v.y + 2.0f * v.w;    // Bottom guardband
        case 4: return 2.0f * v.w - v.y;    // Top guardband
    default: return 1.0f;
    }
}

static int g_aud_tris = 0, g_aud_w_clip = 0, g_aud_gb_clip = 0, g_aud_back_cull = 0, g_aud_front_cull = 0;
// Bridge isolation counters aggregate per 120 submitted display lists.
static uint32_t g_iso_b4_total = 0, g_iso_b4_stack = 0;
static uint32_t g_iso_clip_needed = 0, g_iso_clip_w = 0, g_iso_clip_xy = 0;
static uint32_t g_iso_zero_cw = 0;

static void draw_rsp_tri(uint8_t* rdram, int i0, int i1, int i2, int tile_idx) {
    (void)rdram;
    if (i0 < 0 || i0 >= 32 || i1 < 0 || i1 >= 32 || i2 < 0 || i2 >= 32) return;
    road_emit_record(i0, i1, i2);
    if (g_bridge_source_active && g_cur_seg == 2) {
        // This records pre-clip triangles from *all* scene objects, including
        // triangle commands outside the 0x0C..0x0D static track-list range.
        ++g_bridge_source_tri_count;
        if (g_bridge_source_tri_printed < 3500) {
            ++g_bridge_source_tri_printed;
            const RspVtx &a = g_rsp_vtx[i0], &b = g_rsp_vtx[i1], &c = g_rsp_vtx[i2];
            uint32_t root_caller = 0, root_target = 0;
            if (g_bridge_root_current >= 0 && g_bridge_root_current < g_bridge_root_count) {
                root_caller = g_bridge_roots[g_bridge_root_current].caller;
                root_target = g_bridge_roots[g_bridge_root_current].target;
            }
            renderTrace19("[BridgeSourceTri S%d #%u] pc=%06X tex=%06X root=(%06X,%06X) "
                   "src=(%06X,%06X,%06X) mtxPC=(%06X,%06X,%06X) "
                   "clip=(%.1f,%.1f,%.1f,%.1f)|(%.1f,%.1f,%.1f,%.1f)|(%.1f,%.1f,%.1f,%.1f) "
                   "screen=(%.1f,%.1f)|(%.1f,%.1f)|(%.1f,%.1f)\n",
                   g_bridge_source_stage, g_bridge_source_tri_count,
                   g_pxtrace_cmd_pc, g_timg_addr, root_caller, root_target,
                   g_bridge_source_vertex_addr[i0], g_bridge_source_vertex_addr[i1], g_bridge_source_vertex_addr[i2],
                   g_bridge_source_vertex_mtx_pc[i0], g_bridge_source_vertex_mtx_pc[i1],
                   g_bridge_source_vertex_mtx_pc[i2],
                   a.x,a.y,a.z,a.w, b.x,b.y,b.z,b.w, c.x,c.y,c.z,c.w,
                   a.sx,a.sy,b.sx,b.sy,c.sx,c.sy);
        }
    }
    // Record source triangle submissions for every track material, including
    // those whose vertices are entirely behind the camera.
    if (BridgeSceneMaterial* scene_m = bridge_scene_material(g_pxtrace_cmd_pc)) {
        const RspVtx& a = g_rsp_vtx[i0];
        const RspVtx& b = g_rsp_vtx[i1];
        const RspVtx& c = g_rsp_vtx[i2];
        ++g_bridge_scene_track_tri_total;
        ++scene_m->submitted;
        if (scene_m->submitted == 1) scene_m->first_pc = g_pxtrace_cmd_pc;
        scene_m->last_pc = g_pxtrace_cmd_pc;
        const int n_front = (a.w >= 1.0f ? 1 : 0) +
                            (b.w >= 1.0f ? 1 : 0) + (c.w >= 1.0f ? 1 : 0);
        if (n_front == 0) ++scene_m->all_behind;
        else if (n_front == 3) ++scene_m->all_front;
        else ++scene_m->mixed_w;
        if (BridgeRootInstance* root = bridge_root_active()) {
            ++root->total;
            if (g_timg_addr == 0x002928E0u) {
                ++root->road;
                if (n_front == 0) ++root->roadBehind;
                else if (n_front == 3) ++root->roadFront;
                else ++root->roadMixed;
                if (root->firstRoadTriPC == 0) {
                    root->firstRoadTriPC = g_pxtrace_cmd_pc;
                    root->firstRoadW = a.w;
                    root->firstRoadX = a.sx;
                    root->firstRoadY = a.sy;
                }
            } else if (g_timg_addr == 0x00239330u) ++root->structure;
            else ++root->other;
        }
    }
    const int bridge_clip_category = g_bridge_render_sample ?
        (g_timg_addr == 0x002928E0u ? 0 :
         g_timg_addr == 0x00239330u ? 1 : -1) : -1;
    // The two material IDs are useful *proxies* for road and bridge-structure
    // geometry from earlier traces; neither is assumed to cover every surface.
    if (g_bridge_render_sample) {
        int category = g_timg_addr == 0x002928E0u ? 0 :
                       g_timg_addr == 0x00239330u ? 1 : -1;
        if (category >= 0) {
            ++g_bridge_render_tri_count[category];
            const RspVtx& a = g_rsp_vtx[i0];
            const RspVtx& b = g_rsp_vtx[i1];
            const RspVtx& c = g_rsp_vtx[i2];
            if (a.w < 1.0f || b.w < 1.0f || c.w < 1.0f ||
                std::abs(a.x) > 2*a.w || std::abs(b.x) > 2*b.w || std::abs(c.x) > 2*c.w ||
                std::abs(a.y) > 2*a.w || std::abs(b.y) > 2*b.w || std::abs(c.y) > 2*c.w)
                ++g_bridge_render_tri_clip[category];
            // Retain only the first 10 triangles per material per sampled frame.
            if (g_bridge_render_tri_count[category] <= 10) {
                renderTrace19("[BridgeRenderTri F%d kind=%s] pc=0x%06X tex=0x%06X "
                       "indices=(%d,%d,%d) sourcePC=(%06X,%06X,%06X) "
                       "vtxRAM=(%06X,%06X,%06X) mtxPC=(%06X,%06X,%06X) "
                       "screen=(%.1f,%.1f)|(%.1f,%.1f)|(%.1f,%.1f) "
                       "clipW=(%.1f,%.1f,%.1f) "
                       "clipXY=(%.1f,%.1f)|(%.1f,%.1f)|(%.1f,%.1f)\n",
                       g_dl_frame_idx, category ? "structure" : "road", g_pxtrace_cmd_pc,
                       g_timg_addr, i0, i1, i2,
                       g_bridge_vtx_source_pc[i0], g_bridge_vtx_source_pc[i1], g_bridge_vtx_source_pc[i2],
                       g_bridge_vtx_source_addr[i0], g_bridge_vtx_source_addr[i1], g_bridge_vtx_source_addr[i2],
                       g_bridge_vtx_matrix_pc[i0], g_bridge_vtx_matrix_pc[i1], g_bridge_vtx_matrix_pc[i2],
                       a.sx, a.sy, b.sx, b.sy, c.sx, c.sy, a.w, b.w, c.w,
                       a.x, a.y, b.x, b.y, c.x, c.y);
            }
        }
    }
    if (g_audit_frame == 900) {
        g_aud_tris++;
        const RspVtx &a = g_rsp_vtx[i0], &b = g_rsp_vtx[i1], &c = g_rsp_vtx[i2];
        // Relaxed w clipping for large road/bridge strips
        if (a.w < 0.01f || b.w < 0.01f || c.w < 0.01f) {
            g_aud_w_clip++;
            // return; // allow partial w clipping instead of complete drop
        }
        if (std::abs(a.x) > 2.0f * a.w || std::abs(b.x) > 2.0f * b.w || std::abs(c.x) > 2.0f * c.w ||
            std::abs(a.y) > 2.0f * a.w || std::abs(b.y) > 2.0f * b.w || std::abs(c.y) > 2.0f * c.w) g_aud_gb_clip++;
        float area = (c.sx - a.sx) * (b.sy - a.sy) - (c.sy - a.sy) * (b.sx - a.sx);
        if ((g_geometry_mode & 0x2000u) && area <= 0.0f) g_aud_back_cull++;
        if ((g_geometry_mode & 0x1000u) && area >= 0.0f) g_aud_front_cull++;
    }
    if (g_pxtrace_active) {
        const int src_ids[3] = {i0,i1,i2};
        for (int k = 0; k < 3; ++k) {
            g_pxtrace_src_indices[k] = src_ids[k];
            g_pxtrace_source[k] = g_rsp_vtx[src_ids[k]];
        }
        g_pxtrace_fan = 0;
    }
    // Fast GPU path: if all 3 vertices share a valid MVP matrix, let OpenGL hardware
    // transform, clip, and interpolate at 60 FPS!
    const RspVtx& va = g_rsp_vtx[i0];
    const RspVtx& vb = g_rsp_vtx[i1];
    const RspVtx& vc = g_rsp_vtx[i2];
    if (va.valid_w && vb.valid_w && vc.valid_w &&
        va.mvp_idx >= 0 && va.mvp_idx == vb.mvp_idx && vb.mvp_idx == vc.mvp_idx) {
        emit_gpu_tri(va, vb, vc, tile_idx, true);
        return;
    }

    RspVtx poly_a[12];
    RspVtx poly_b[12];
    poly_a[0] = g_rsp_vtx[i0];
    poly_a[1] = g_rsp_vtx[i1];
    poly_a[2] = g_rsp_vtx[i2];
    int n_verts = 3;

    bool fast_ok = true;
    for (int k = 0; k < 3; ++k) {
        if (poly_a[k].w < 1.0f || std::abs(poly_a[k].x) > 2.0f * poly_a[k].w || std::abs(poly_a[k].y) > 2.0f * poly_a[k].w) {
            fast_ok = false;
            break;
        }
    }
    if (fast_ok) {
        if (bridge_clip_category >= 0) ++g_bridge_render_fast[bridge_clip_category];
        g_dbg_current_tri_clipped = false;
        rasterize_screen_tri(poly_a[0], poly_a[1], poly_a[2], tile_idx);
        return;
    }
    // DIAGNOSTIC A/B: discard only triangles that need software clipping.
    // This is intentionally NOT a fix and will create holes in visible geometry.
    ++g_iso_clip_needed;
    bool clip_w = false, clip_xy = false;
    for (int k = 0; k < 3; ++k) {
        const RspVtx& v = poly_a[k];
        if (v.w < 1.0f) clip_w = true;
        if (std::abs(v.x) > 2.0f * v.w || std::abs(v.y) > 2.0f * v.w) clip_xy = true;
    }
    if (clip_w) ++g_iso_clip_w;
    if (clip_xy) ++g_iso_clip_xy;
    static const bool iso_drop_clipped = std::getenv("CRUISN_DROP_CLIPPED") != nullptr;
    if (iso_drop_clipped) return;

    RspVtx* cur_poly = poly_a;
    RspVtx* nxt_poly = poly_b;
    for (int plane = 0; plane < 5; ++plane) {
        int out_n = 0;
        for (int e = 0; e < n_verts; ++e) {
            const RspVtx& a = cur_poly[e];
            const RspVtx& b = cur_poly[(e + 1) % n_verts];
            float da = clip_plane_dist(a, plane);
            float db = clip_plane_dist(b, plane);
            if (da >= 0.0f) {
                if (out_n < 12) nxt_poly[out_n++] = a;
            }
            if ((da >= 0.0f) != (db >= 0.0f)) {
                float denom = da - db;
                float t = (std::abs(denom) > 1e-6f) ? (da / denom) : 0.0f;
                if (out_n < 12) nxt_poly[out_n++] = lerp_rsp_vtx(a, b, std::clamp(t, 0.0f, 1.0f));
            }
        }
        n_verts = out_n;
        if (n_verts < 3) {
            if (bridge_clip_category >= 0) ++g_bridge_render_clip_rejected[bridge_clip_category];
            return;
        }
        std::swap(cur_poly, nxt_poly);
    }

    if (bridge_clip_category >= 0) ++g_bridge_render_clip_kept[bridge_clip_category];
    g_dbg_current_tri_clipped = true;
    for (int k = 1; k + 1 < n_verts; ++k) {
        if (g_pxtrace_active) g_pxtrace_fan = k - 1;
        rasterize_screen_tri(cur_poly[0], cur_poly[k], cur_poly[k + 1], tile_idx);
    }
    g_dbg_current_tri_clipped = false;
}

static void draw_texrect(int ulx_fp, int uly_fp, int lrx_fp, int lry_fp, int tile_idx,
                         int16_t s_fp, int16_t t_fp, int16_t dsdx_fp, int16_t dtdy_fp, bool flip) {
    ++y3_rect;
    const qol::Settings cfg = qol::g_settings;
    uint32_t cycle_type = (g_othermode_h >> 20) & 3u;
    bool two_cycle = (cycle_type == 1u);
    bool copy_mode = (cycle_type == 2u);

    float x0 = (float)(ulx_fp >> 2);
    float y0 = (float)(uly_fp >> 2);
    float x1 = (float)(copy_mode ? ((lrx_fp >> 2) + 1) : (lrx_fp >> 2));
    float y1 = (float)(copy_mode ? ((lry_fp >> 2) + 1) : (lry_fp >> 2));
    if (x1 <= x0 || y1 <= y0) return;

    const RspTile& tile = g_tiles[tile_idx & 7];
    float uls_f = tile.uls / 4.0f;
    float ult_f = tile.ult / 4.0f;
    float s_start = (float)s_fp / 32.0f;
    float t_start = (float)t_fp / 32.0f;
    float dsdx = (float)dsdx_fp / 1024.0f;
    float dtdy = (float)dtdy_fp / 1024.0f;
    if (copy_mode) dsdx *= 0.25f;

    float shift_s = 1.0f, shift_t = 1.0f;
    if (tile.shifts > 0 && tile.shifts <= 10) shift_s = 1.0f / (float)(1 << tile.shifts);
    else if (tile.shifts > 10) shift_s = (float)(1 << (16 - tile.shifts));
    if (tile.shiftt > 0 && tile.shiftt <= 10) shift_t = 1.0f / (float)(1 << tile.shiftt);
    else if (tile.shiftt > 10) shift_t = (float)(1 << (16 - tile.shiftt));

    int tw = (tile.lrs >= tile.uls) ? (((tile.lrs - tile.uls) >> 2) + 1) : ((tile.masks > 0) ? (1 << tile.masks) : 32);
    int th = (tile.lrt >= tile.ult) ? (((tile.lrt - tile.ult) >> 2) + 1) : ((tile.maskt > 0) ? (1 << tile.maskt) : 32);
    if (tw <= 0) tw = (tile.masks > 0) ? (1 << tile.masks) : 32;
    if (th <= 0) th = (tile.maskt > 0) ? (1 << tile.maskt) : 32;
    const hd::CachedTex& ctex = hd::g_tex_cache.fetch(
        tile, tw, th, g_tmem, g_tlut, g_tlut_loaded, cfg,
        [&](int u, int v, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
            sample_tmem_texel_rgba(tile, u, v, r, g, b, a);
        });

    glr::DrawCmd cmd{};
    cmd.mvp_idx = -1;
    // Before 3D world renders (sky, horizon, 2D menu screens) OR full-width fades: fill 16:9 edge-to-edge (zero black bars!)
    const bool fill_wide = (!glr::g_bridge.frame_has_3d_persp) || (x0 <= 16.0f && x1 >= 304.0f);
    cmd.space_mode = fill_wide ? glr::SPACE_2D_FILL : glr::SPACE_2D_HUD;
    cmd.tex_hash = ctex.hash;
    cmd.tex_w = ctex.w;
    cmd.tex_h = ctex.h;
    cmd.tex_scale = ctex.scale;
    cmd.use_tex = 1;
    cmd.is_cutout = ctex.is_cutout ? 1 : 0;
    cmd.cms = tile.cms; cmd.cmt = tile.cmt; cmd.masks = tile.masks; cmd.maskt = tile.maskt;
    cmd.sc_ulx = g_scissor_ulx; cmd.sc_uly = g_scissor_uly;
    cmd.sc_lrx = g_scissor_lrx; cmd.sc_lry = g_scissor_lry;

    cmd.cc_a0 = g_cc_a0; cmd.cc_b0 = g_cc_b0; cmd.cc_c0 = g_cc_c0; cmd.cc_d0 = g_cc_d0;
    cmd.cc_Aa0 = g_cc_Aa0; cmd.cc_Ab0 = g_cc_Ab0; cmd.cc_Ac0 = g_cc_Ac0; cmd.cc_Ad0 = g_cc_Ad0;
    cmd.cc_a1 = g_cc_a1; cmd.cc_b1 = g_cc_b1; cmd.cc_c1 = g_cc_c1; cmd.cc_d1 = g_cc_d1;
    cmd.cc_Aa1 = g_cc_Aa1; cmd.cc_Ab1 = g_cc_Ab1; cmd.cc_Ac1 = g_cc_Ac1; cmd.cc_Ad1 = g_cc_Ad1;
    cmd.prim[0] = g_prim_r / 255.0f; cmd.prim[1] = g_prim_g / 255.0f;
    cmd.prim[2] = g_prim_b / 255.0f; cmd.prim[3] = g_prim_a / 255.0f;
    cmd.env[0]  = g_env_r  / 255.0f; cmd.env[1]  = g_env_g  / 255.0f;
    cmd.env[2]  = g_env_b  / 255.0f; cmd.env[3]  = g_env_a  / 255.0f;
    cmd.fog[0]  = g_fog_r  / 255.0f; cmd.fog[1]  = g_fog_g  / 255.0f;
    cmd.fog[2]  = g_fog_b  / 255.0f; cmd.fog[3]  = g_fog_a  / 255.0f;
    cmd.two_cycle = two_cycle ? 1 : 0;
    cmd.copy_mode = copy_mode ? 1 : 0;
    cmd.is_texrect = 1;

    float dx = x1 - x0;
    float dy = y1 - y0;
    auto uv_at = [&](float px, float py, float& uo, float& vo) {
        float cs = flip ? (s_start + py * dsdx) : (s_start + px * dsdx);
        float ct = flip ? (t_start + px * dtdy) : (t_start + py * dtdy);
        uo = cs * shift_s - uls_f;
        vo = ct * shift_t - ult_f;
    };
    float u00, v00, u10, v10, u11, v11, u01, v01;
    uv_at(0.0f, 0.0f, u00, v00);
    uv_at(dx,   0.0f, u10, v10);
    uv_at(dx,   dy,   u11, v11);
    uv_at(0.0f, dy,   u01, v01);

    glr::GlVertex q0{x0, y0, 0.0f, 1.0f, u00, v00, 1, 1, 1, 1};
    glr::GlVertex q1{x1, y0, 0.0f, 1.0f, u10, v10, 1, 1, 1, 1};
    glr::GlVertex q2{x1, y1, 0.0f, 1.0f, u11, v11, 1, 1, 1, 1};
    glr::GlVertex q3{x0, y1, 0.0f, 1.0f, u01, v01, 1, 1, 1, 1};
    glr::g_bridge.working->push_quad(cmd, q0, q1, q2, q3);
}

static void execute_fast3d_dl(uint8_t* rdram, uint32_t dl_vram, int depth) {
    if (depth > 16) return;
    if (depth == 0) {
        // Flush the previous sampled frame before starting the next display list.
        pxtrace_finish_frame();
        if (g_dl_frame_idx > 0 && (g_dl_frame_idx % 120 == 0)) {
            renderTrace19("[BridgeIso F%d] B4=%u B4_stack=%u clip_required=%u clip_w=%u clip_xy=%u zero_cw=%u\n",
                   g_dl_frame_idx, g_iso_b4_total, g_iso_b4_stack,
                   g_iso_clip_needed, g_iso_clip_w, g_iso_clip_xy, g_iso_zero_cw);
            (void)(diagnostics19 ? fflush(stdout) : 0);
            g_iso_b4_total = g_iso_b4_stack = 0;
            g_iso_clip_needed = g_iso_clip_w = g_iso_clip_xy = 0;
            g_iso_zero_cw = 0;
        }
        if (g_dl_frame_idx > 0 && (g_dl_frame_idx % 120 == 0) && g_frame_3d_cnt > 0) {
            renderTrace19("[Frame3DSummary F%d cb=0x%08X seg=%u] total3D=%d close3D(<5000)=%d min_w=%.1f max_w=%.1f\n",
                   g_dl_frame_idx, g_cur_state_cb, g_cur_seg,
                   g_frame_3d_cnt, g_frame_close3d_cnt, g_frame_min_w, g_frame_max_w);
            renderTrace19("[ZProbe F%d] triangles_with_Z_UPD_but_no_Z_CMP=%d\n",
                   g_dl_frame_idx, g_probe_zupdate_no_zcompare);
            (void)(diagnostics19 ? fflush(stdout) : 0);
        }
        g_dl_frame_idx++;
        g_frame_3d_cnt = 0;
        g_frame_close3d_cnt = 0;
        g_probe_zupdate_no_zcompare = 0;
        g_probe_mtx_this_frame = 0;
        g_frame_min_w = 1e9f;
        g_frame_max_w = 0.0f;
        g_cur_state_cb = (uint32_t)MEM_W(0, E9_BIND_A992E97CF17029CEDCF8);
        g_cur_seg = (uint32_t)MEM_W(0, E9_BIND_F88A31B1B5CEB7970F7D);
        pxtrace_begin_frame();
        g_model_sp = 0;
        for (int zi = 0; zi < 320 * 240; ++zi) g_zbuf[zi] = 1e9f;
        g_scissor_ulx = 0; g_scissor_uly = 0; g_scissor_lrx = 320; g_scissor_lry = 240;
        glr::g_bridge.begin_dl(g_cur_seg);
    }
    uint32_t pc = resolve_rsp_addr(dl_vram);
    static int dbg_tri_logs = 0;
    int active_tile = 0;

    for (int step = 0; step < 32768; ++step) {
        if (pc + 8 > 0x00800000u) break;
        uint32_t w0 = (uint32_t)MEM_W(0, E9_BIND_AE056E11E2EC996FFA95 | pc);
        uint32_t w1 = (uint32_t)MEM_W(4, E9_BIND_AE056E11E2EC996FFA95 | pc);
        pc += 8;
        uint8_t op = (uint8_t)(w0 >> 24);
        if (g_pxtrace_active || g_road_emit_enabled || g_bridge_render_sample ||
            g_bridge_scene_active) g_pxtrace_cmd_pc = pc - 8;
        if (z7c2b::capture.active && (op==0xFF || op==0xFD || op==0xF5 || op==0xF4 ||
            op==0xF3 || op==0xF2 || op==0xF0 || op==0xED || op==0xF6 || op==0xFC || op==0xBA || op==0xB9))
            z7c2b::capture.event({pc-8,w0,w1,0,0,g_timg_addr,g_cimg_addr,g_othermode_h,0,0});
        static int s_b2b3_logs = 0;
        if ((op == 0xB2 || op == 0xB3) && s_b2b3_logs < 100) {
            s_b2b3_logs++;
            renderTrace19("  [B-Op #%d pc=0x%08X] op=0x%02X w0=0x%08X w1=0x%08X (mtx_sp=%d)\n",
                   s_b2b3_logs, pc - 8, op, w0, w1, g_model_sp);
        }

        if (op == 0xB8) { // G_ENDDL
            break;
        } else if (op == 0x06) { // G_DL
            uint8_t branch = (uint8_t)((w0 >> 16) & 0xFF);
            if (g_bridge_scene_active)
                bridge_scene_track_dl(pc - 8, resolve_rsp_addr(w1), depth);
            if (branch == 0) {
                // Only top-level calls establish a root instance. Nested calls
                // inherit it so all their triangles are attributed to the parent.
                const int prev_root = g_bridge_root_current;
                if (depth == 0 && g_bridge_scene_active)
                    g_bridge_root_current = bridge_root_begin(pc - 8, resolve_rsp_addr(w1));
                execute_fast3d_dl(rdram, w1, depth + 1);
                if (depth == 0 && g_bridge_scene_active)
                    g_bridge_root_current = prev_root;
            } else {
                pc = resolve_rsp_addr(w1);
            }
        } else if (op == 0xBC) { // G_MOVEWORD
            uint8_t index = (uint8_t)(w0 & 0xFF);
            uint16_t offset = (uint16_t)((w0 >> 8) & 0xFFFF);
            if (index == 0x06 && (offset / 4) < 16) {
                uint32_t seg_idx = offset / 4;
                if (seg_idx != 2 || (w1 & 0x00FFFFFFu) >= 0x00100000u) {
                    g_rsp_segments[seg_idx] = w1 & 0x00FFFFFFu;
                }
            } else if (index == 0x0C) { // G_MW_POINTS (gSPModifyVertex)
                int vtx_slot = offset / 40;
                int field    = offset % 40;
                if (vtx_slot >= 0 && vtx_slot < 32) {
                    if (field == 0x14) { // G_MWO_POINT_ST
                        int16_t st_s = (int16_t)((w1 >> 16) & 0xFFFFu);
                        int16_t st_t = (int16_t)(w1 & 0xFFFFu);
                        g_rsp_vtx[vtx_slot].s = (float)st_s / 32.0f;
                        g_rsp_vtx[vtx_slot].t = (float)st_t / 32.0f;
                    } else if (field == 0x10) { // G_MWO_POINT_RGBA
                        g_rsp_vtx[vtx_slot].r = (uint8_t)((w1 >> 24) & 0xFFu);
                        g_rsp_vtx[vtx_slot].g = (uint8_t)((w1 >> 16) & 0xFFu);
                        g_rsp_vtx[vtx_slot].b = (uint8_t)((w1 >> 8)  & 0xFFu);
                        g_rsp_vtx[vtx_slot].a = (uint8_t)(w1 & 0xFFu);
                    }
                }
            } else if (index == 0x08) { // G_MW_FOG
                g_fog_mul = (int16_t)((w1 >> 16) & 0xFFFFu);
                g_fog_off = (int16_t)(w1 & 0xFFFFu);
                g_fog_params_set = true;
            }
        } else if (op == 0x03) { // G_MOVEMEM
            uint8_t idx = (uint8_t)((w0 >> 16) & 0xFF);
            uint32_t addr = resolve_rsp_addr(w1);
            if (idx == 0x80 && addr + 16 <= 0x00800000u) { // G_MV_VIEWPORT
                g_vp_scale[0] = (float)MEM_H(0,  E9_BIND_AE056E11E2EC996FFA95 | addr) / 4.0f;
                g_vp_scale[1] = (float)MEM_H(2,  E9_BIND_AE056E11E2EC996FFA95 | addr) / 4.0f;
                g_vp_scale[2] = (float)MEM_H(4,  E9_BIND_AE056E11E2EC996FFA95 | addr) / 4.0f;
                g_vp_trans[0] = (float)MEM_H(8,  E9_BIND_AE056E11E2EC996FFA95 | addr) / 4.0f;
                g_vp_trans[1] = (float)MEM_H(10, E9_BIND_AE056E11E2EC996FFA95 | addr) / 4.0f;
                g_vp_trans[2] = (float)MEM_H(12, E9_BIND_AE056E11E2EC996FFA95 | addr) / 4.0f;
                static int vp_dbg = 0;
                if (vp_dbg++ < 5) {
                    renderTrace19("  [VpDbg %d] addr=0x%06X scale=(%.1f,%.1f,%.1f) trans=(%.1f,%.1f,%.1f)\n",
                           vp_dbg, addr, g_vp_scale[0], g_vp_scale[1], g_vp_scale[2], g_vp_trans[0], g_vp_trans[1], g_vp_trans[2]);
                    (void)(diagnostics19 ? fflush(stdout) : 0);
                }
            }
        } else // [RDP-Audit-Full] & Sub-DL tracer for roadside sign (0x8002621C)
        {
            static bool seen_fmt_siz[8][4] = {false};
            static uint64_t seen_combine[64] = {0};
            static int num_seen_combine = 0;
            static uint32_t seen_other_l[32] = {0};
            static int num_seen_other_l = 0;
            static bool seen_unhandled[256] = {false};
            static int sign_dl_log = 0;

            uint32_t cur_cb = (uint32_t)MEM_W(0, E9_BIND_A992E97CF17029CEDCF8);
            if (cur_cb == E9_BIND_CFBF5B6B6B2EE94ED73F && sign_dl_log < 320) {
                renderTrace19("  [Sign-DL d=%d] w0=%08X w1=%08X (op=0x%02X)\n", depth, w0, w1, (unsigned)op);
                sign_dl_log++;
            }

            if (op == 0xF5) {
                int a_fmt = (w0 >> 21) & 0x07;
                int a_siz = (w0 >> 19) & 0x03;
                int a_t   = (w1 >> 24) & 0x07;
                if (a_t == 0 && !seen_fmt_siz[a_fmt][a_siz]) {
                    seen_fmt_siz[a_fmt][a_siz] = true;
                    renderTrace19("  [RDP-Audit] New Tile0 Format: fmt=%d siz=%d (cms=%d cmt=%d masks=%d maskt=%d)\n",
                           a_fmt, a_siz, (w1 >> 8) & 3, (w1 >> 18) & 3, (w1 >> 4) & 0xF, (w1 >> 14) & 0xF);
                }
            } else if (op == 0xFC) {
                uint64_t key = ((uint64_t)(w0 & 0x00FFFFFF) << 32) | w1;
                bool found = false;
                for (int i = 0; i < num_seen_combine; ++i) if (seen_combine[i] == key) { found = true; break; }
                if (!found && num_seen_combine < 64) {
                    seen_combine[num_seen_combine++] = key;
                    int c_a0 = (w0 >> 20) & 0xF, c_c0 = (w0 >> 15) & 0x1F, a_a0 = (w0 >> 12) & 0x7, a_c0 = (w0 >> 9) & 0x7;
                    int c_b0 = (w1 >> 28) & 0xF, c_d0 = (w1 >> 15) & 0x7,  a_b0 = (w1 >> 12) & 0x7, a_d0 = (w1 >> 9) & 0x7;
                    renderTrace19("  [RDP-Audit] New G_SETCOMBINE: w0=0x%08X w1=0x%08X | RGB=(%d-%d)*%d+%d Alpha=(%d-%d)*%d+%d\n",
                           w0, w1, c_a0, c_b0, c_c0, c_d0, a_a0, a_b0, a_c0, a_d0);
                }
            } else if (op == 0xB9) {
                bool found = false;
                for (int i = 0; i < num_seen_other_l; ++i) if (seen_other_l[i] == w1) { found = true; break; }
                if (!found && num_seen_other_l < 32) {
                    seen_other_l[num_seen_other_l++] = w1;
                    renderTrace19("  [RDP-Audit] New G_SETOTHERMODE_L: w0=0x%08X w1=0x%08X\n", w0, w1);
                }
            } else if (op != 0x00 && op != 0x01 && op != 0x03 && op != 0x04 && op != 0x06 &&
                       op != 0xB6 && op != 0xB7 && op != 0xB8 && op != 0xBA && op != 0xBC &&
                       op != 0xBD && op != 0xBF && op != 0xE4 && op != 0xE6 && op != 0xE7 &&
                       op != 0xE8 && op != 0xE9 && op != 0xED && op != 0xF0 && op != 0xF2 &&
                       op != 0xF3 && op != 0xF4 && op != 0xF5 && op != 0xF9 && op != 0xBB && op != 0xB4 && op != 0xF6 && op != 0xF7 && op != 0xF8 &&
                       op != 0xFA && op != 0xFB && op != 0xFD && op != 0xFE && op != 0xFF) {
                if (!seen_unhandled[op]) {
                    seen_unhandled[op] = true;
                    renderTrace19("  [RDP-Audit] Unhandled DL Opcode: 0x%02X (w0=0x%08X w1=0x%08X)\n", (unsigned)op, w0, w1);
                }
            }
        }
        if (op == 0x01) { // G_MTX
            uint8_t flags = (uint8_t)((w0 >> 16) & 0xFF);
            uint32_t addr = resolve_rsp_addr(w1);
            // Diagnostic A/B switch: default preserves the historical +0x40 adjustment.
            // Run with CRUISN_MTX_RAW=1 to test the literal display-list pointer.
            static const bool mtx_raw_test = std::getenv("CRUISN_MTX_RAW") != nullptr;
            if (addr >= 0x00360000u && !mtx_raw_test) {
                addr += 0x40u;
            }
            if (addr + 64 <= 0x00800000u) {
                bool any_non_zero = false;
                bool is_contiguous_16_16 = false; // Shared with MtxProbe below.
                for (int w_i = 0; w_i < 16; ++w_i) {
                    if (MEM_W(w_i * 4, E9_BIND_AE056E11E2EC996FFA95 | addr) != 0) {
                        any_non_zero = true;
                        break;
                    }
                }
                float m[4][4] = {{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};
                if (any_non_zero) {
                    uint32_t w15 = (uint32_t)MEM_W(60, E9_BIND_AE056E11E2EC996FFA95 | addr);
                    uint16_t h15_int = (uint16_t)MEM_HU(30, E9_BIND_AE056E11E2EC996FFA95 | addr);
                    is_contiguous_16_16 = (addr >= 0x00360000u) || (w15 == 0x00010000u && h15_int == 0);
                    for (int r = 0; r < 4; ++r) {
                        for (int c = 0; c < 4; ++c) {
                            if (is_contiguous_16_16) {
                                int32_t fixed = MEM_W((r * 4 + c) * 4, E9_BIND_AE056E11E2EC996FFA95 | addr);
                                m[r][c] = (float)fixed / 65536.0f;
                            } else {
                                int off = (r * 4 + c) * 2;
                                int16_t ip = MEM_H(off, E9_BIND_AE056E11E2EC996FFA95 | addr);
                                uint16_t fp = (uint16_t)MEM_HU(32 + off, E9_BIND_AE056E11E2EC996FFA95 | addr);
                                int32_t fixed = ((int32_t)ip << 16) | fp;
                                m[r][c] = (float)fixed / 65536.0f;
                            }
                        }
                    }
                }
                // Non-invasive audit: capture the matrix-pointer translation and
                // decoding mode around the bridge, without changing either.
                if (g_dl_frame_idx >= 900 && g_dl_frame_idx <= 1680 &&
                    (g_dl_frame_idx % 60) == 0 && g_probe_mtx_this_frame++ < 16) {
                    const uint32_t raw_addr = resolve_rsp_addr(w1);
                    renderTrace19("[MtxProbe F%d] pc=0x%06X flags=0x%02X w1=0x%08X raw=0x%06X used=0x%06X layout=%s row3=(%.2f,%.2f,%.2f,%.2f)\n",
                           g_dl_frame_idx, pc - 8, flags, w1, raw_addr, addr,
                           is_contiguous_16_16 ? "contiguous" : "split",
                           m[3][0], m[3][1], m[3][2], m[3][3]);
                }
                static int mtx_dbg = 0;
                if (mtx_dbg++ < 8) {
                    renderTrace19("  [MtxDbg %d] flags=0x%02X addr=0x%06X row0=(%.3f,%.3f,%.3f,%.3f) row1=(%.3f,%.3f,%.3f,%.3f) row2=(%.3f,%.3f,%.3f,%.3f) row3=(%.3f,%.3f,%.3f,%.3f)\n",
                           mtx_dbg, flags, addr,
                           m[0][0], m[0][1], m[0][2], m[0][3],
                           m[1][0], m[1][1], m[1][2], m[1][3],
                           m[2][0], m[2][1], m[2][2], m[2][3],
                           m[3][0], m[3][1], m[3][2], m[3][3]);
                    (void)(diagnostics19 ? fflush(stdout) : 0);
                }
                static int race_mtx_logs = 0;
                if (g_audit_frame == 900 && race_mtx_logs < 25) {
                    race_mtx_logs++;
                    renderTrace19("  [RaceMtx #%d] w0=0x%08X w1=0x%08X resolved=0x%06X r0=(%.3f,%.3f,%.3f,%.3f) r3=(%.2f,%.2f,%.2f,%.2f)\n",
                           race_mtx_logs, w0, w1, addr,
                           m[0][0], m[0][1], m[0][2], m[0][3],
                           m[3][0], m[3][1], m[3][2], m[3][3]);
                }
                if (flags & 0x01) { // G_MTX_PROJECTION
                    if (flags & 0x02) memcpy(g_proj_mtx, m, sizeof(m));
                    else mtx_mul(g_proj_mtx, m, g_proj_mtx);
                } else { // G_MTX_MODELVIEW
                    if ((flags & 0x04) && g_model_sp < 15) {
                        memcpy(g_model_stack[g_model_sp++], g_model_mtx, sizeof(g_model_mtx));
                    }
                    if (flags & 0x02) memcpy(g_model_mtx, m, sizeof(m));
                    else mtx_mul(g_model_mtx, m, g_model_mtx);
                }
                update_mvp();
                if (g_bridge_source_active) {
                    g_bridge_source_last_mtx_pc = pc - 8;
                    g_bridge_source_last_mtx_addr = addr;
                    renderTrace19("[BridgeSourceMtx S%d] pc=%06X raw=%06X used=%06X "
                           "flags=%02X modelRow3=(%.2f,%.2f,%.2f,%.2f) "
                           "mvpRow3=(%.2f,%.2f,%.2f,%.2f)\n",
                           g_bridge_source_stage, pc - 8, resolve_rsp_addr(w1), addr, flags,
                           g_model_mtx[3][0],g_model_mtx[3][1],g_model_mtx[3][2],g_model_mtx[3][3],
                           g_mvp_mtx[3][0],g_mvp_mtx[3][1],g_mvp_mtx[3][2],g_mvp_mtx[3][3]);
                }
                if (g_bridge_render_sample) {
                    ++g_bridge_render_mtx_count;
                    g_bridge_last_matrix_pc = pc - 8;
                    // First 32 matrices give scene context. Also print the
                    // later DL matrices (normally missed by the original cap)
                    // that are actually used by road/bridge geometry.
                    if (g_bridge_render_mtx_count <= 32 ||
                        ((pc - 8) >= 0x0039FA00u && (pc - 8) < 0x003A1000u)) {
                        renderTrace19("[BridgeRenderMtx F%d #%u] pc=0x%06X depth=%d "
                               "flags=0x%02X raw=0x%06X used=0x%06X layout=%s "
                               "stack=%d r0=(%.3f,%.3f,%.3f,%.3f) "
                               "r1=(%.3f,%.3f,%.3f,%.3f) "
                               "r2=(%.3f,%.3f,%.3f,%.3f) "
                               "r3=(%.3f,%.3f,%.3f,%.3f)\n",
                               g_dl_frame_idx, g_bridge_render_mtx_count,
                               pc - 8, depth, flags, resolve_rsp_addr(w1), addr,
                               is_contiguous_16_16 ? "contiguous" : "split", g_model_sp,
                               m[0][0],m[0][1],m[0][2],m[0][3],
                               m[1][0],m[1][1],m[1][2],m[1][3],
                               m[2][0],m[2][1],m[2][2],m[2][3],
                               m[3][0],m[3][1],m[3][2],m[3][3]);
                    }
                }
            }
        } else if (op == 0xBD) { // G_POPMTX
            if (g_model_sp > 0) {
                memcpy(g_model_mtx, g_model_stack[--g_model_sp], sizeof(g_model_mtx));
                update_mvp();
            }
        } else if (op == 0xBB) { // G_TEXTURE
            active_tile = (w0 >> 8) & 0x07;
            uint16_t sc_s = (uint16_t)((w1 >> 16) & 0xFFFFu);
            uint16_t sc_t = (uint16_t)(w1 & 0xFFFFu);
            if (sc_s != 0) g_tex_scale_s = (sc_s == 0xFFFFu) ? 1.0f : ((float)sc_s / 65536.0f);
            if (sc_t != 0) g_tex_scale_t = (sc_t == 0xFFFFu) ? 1.0f : ((float)sc_t / 65536.0f);
        } else if (op == 0x04) { // G_VTX
            int n = ((w0 >> 20) & 0x0F) + 1;
            int v0_idx = (w0 >> 16) & 0x0F;
            uint32_t addr = resolve_rsp_addr(w1);

            glr::MvpEntry me{};
            std::memcpy(me.model, g_model_mtx, sizeof(me.model));
            std::memcpy(me.proj, g_proj_mtx, sizeof(me.proj));
            std::memcpy(me.mvp, g_mvp_mtx, sizeof(me.mvp));
            // Use slot-invariant vertex buffer address (+ count) so triple-buffered DLs match across frames!
            me.vtx_key = (uint64_t(addr) << 8) | uint64_t(n & 0xFF);
            me.is_perspective = g_is_perspective_proj;
            me.vp_tx = g_vp_trans[0]; me.vp_ty = g_vp_trans[1];
            me.vp_sx = g_vp_scale[0]; me.vp_sy = g_vp_scale[1];
            me.fog_mul = (float)g_fog_mul; me.fog_off = (float)g_fog_off;
            me.fog_vtx = ((g_geometry_mode & 0x00010000u) != 0 && g_fog_params_set);
            int32_t cur_mvp_idx = glr::g_bridge.working->push_mvp(me);

            float sum_ox = 0.0f, sum_oy = 0.0f, sum_oz = 0.0f, sum_w = 0.0f;
            int loaded_n = 0;
            uint64_t geom_hash = 14695981039346656037ull ^ uint64_t(n & 0xFF);
            for (int i = 0; i < n && (v0_idx + i) < 32; ++i) {
                uint32_t va = addr + i * 16;
                if (va + 16 > 0x00800000u) break;
                int16_t raw_x = MEM_H(0, E9_BIND_AE056E11E2EC996FFA95 | va);
                int16_t raw_y = MEM_H(2, E9_BIND_AE056E11E2EC996FFA95 | va);
                int16_t raw_z = MEM_H(4, E9_BIND_AE056E11E2EC996FFA95 | va);
                float vx = (float)raw_x;
                float vy = (float)raw_y;
                float vz = (float)raw_z;
                geom_hash = (geom_hash ^ ((uint64_t(uint16_t(raw_x)) << 32) | (uint64_t(uint16_t(raw_y)) << 16) | uint64_t(uint16_t(raw_z)))) * 1099511628211ull;
                sum_ox += vx; sum_oy += vy; sum_oz += vz;
                ++loaded_n;
                int16_t raw_s = MEM_H(8,  E9_BIND_AE056E11E2EC996FFA95 | va);
                int16_t raw_t = MEM_H(10, E9_BIND_AE056E11E2EC996FFA95 | va);

                float cx = vx * g_mvp_mtx[0][0] + vy * g_mvp_mtx[1][0] + vz * g_mvp_mtx[2][0] + g_mvp_mtx[3][0];
                float cy = vx * g_mvp_mtx[0][1] + vy * g_mvp_mtx[1][1] + vz * g_mvp_mtx[2][1] + g_mvp_mtx[3][1];
                float cz = vx * g_mvp_mtx[0][2] + vy * g_mvp_mtx[1][2] + vz * g_mvp_mtx[2][2] + g_mvp_mtx[3][2];
                float cw = vx * g_mvp_mtx[0][3] + vy * g_mvp_mtx[1][3] + vz * g_mvp_mtx[2][3] + g_mvp_mtx[3][3];
                sum_w += cw;

                RspVtx& dst = g_rsp_vtx[v0_idx + i];
                dst.ox = vx; dst.oy = vy; dst.oz = vz;
                dst.mvp_idx = cur_mvp_idx;
                dst.valid_w = (std::abs(cw) > 1e-5f);
                if (g_bridge_source_active) {
                    g_bridge_source_vertex_addr[v0_idx + i] = va;
                    g_bridge_source_vertex_mtx_pc[v0_idx + i] = g_bridge_source_last_mtx_pc;
                }
                if (g_bridge_render_sample) {
                    g_bridge_vtx_matrix_pc[v0_idx + i] = g_bridge_last_matrix_pc;
                    g_bridge_vtx_source_pc[v0_idx + i] = pc - 8;
                    g_bridge_vtx_source_addr[v0_idx + i] = va;
                }
                dst.x = cx; dst.y = cy; dst.z = cz; dst.w = cw;
                if (std::abs(cw) > 1e-5f) {
                    float effective_cw = (cw < 0.01f) ? 0.01f : cw;
                float ndc_x = cx / effective_cw;
                float ndc_y = cy / effective_cw;
                float ndc_z = cz / effective_cw;
                    dst.sx = g_vp_trans[0] + ndc_x * g_vp_scale[0];
                    dst.sy = g_vp_trans[1] - ndc_y * g_vp_scale[1];
                    dst.sz = g_vp_trans[2] + ndc_z * g_vp_scale[2];
                    dst.w  = cw;
                } else {
                    ++g_iso_zero_cw; // Existing w=1 fallback is preserved.
                    dst.sx = 160.0f + vx;
                    dst.sy = 120.0f - vy;
                    dst.sz = 0.5f;
                    dst.w  = 1.0f;
                }
                static int vtx_raw_dbg = 0;
                if (vtx_raw_dbg < 8) {
                    vtx_raw_dbg++;
                    renderTrace19("  [VtxDbg %d] i=%d v=(%.1f,%.1f,%.1f) -> screen=(%.1f,%.1f) st=(%d,%d)\n",
                           vtx_raw_dbg, i, vx, vy, vz, dst.sx, dst.sy, raw_s, raw_t);
                    (void)(diagnostics19 ? fflush(stdout) : 0);
                }
                dst.s = ((float)raw_s * g_tex_scale_s) / 32.0f;
                dst.t = ((float)raw_t * g_tex_scale_t) / 32.0f;
                dst.r = (uint8_t)MEM_BU(12, E9_BIND_AE056E11E2EC996FFA95 | va);
                dst.g = (uint8_t)MEM_BU(13, E9_BIND_AE056E11E2EC996FFA95 | va);
                dst.b = (uint8_t)MEM_BU(14, E9_BIND_AE056E11E2EC996FFA95 | va);
                if ((g_geometry_mode & 0x00010000u) != 0 && g_fog_params_set) {
                    float ndc_z_fog = (cw > 0.01f) ? (cz / cw) : 1.0f;
                    int fog_val = (int)(ndc_z_fog * (float)g_fog_mul + (float)g_fog_off);
                    dst.a = (uint8_t)std::clamp(fog_val, 0, 255);
                } else {
                    dst.a = (uint8_t)MEM_BU(15, E9_BIND_AE056E11E2EC996FFA95 | va);
                }
            }
            if (loaded_n > 0 && cur_mvp_idx >= 0 && cur_mvp_idx < (int32_t)glr::g_bridge.working->mvps.size()) {
                auto& me_out = glr::g_bridge.working->mvps[(size_t)cur_mvp_idx];
                const float inv_n = 1.0f / (float)loaded_n;
                const float mox = sum_ox * inv_n, moy = sum_oy * inv_n, moz = sum_oz * inv_n;
                me_out.cam_x = mox * g_model_mtx[0][0] + moy * g_model_mtx[1][0] + moz * g_model_mtx[2][0] + g_model_mtx[3][0];
                me_out.cam_y = mox * g_model_mtx[0][1] + moy * g_model_mtx[1][1] + moz * g_model_mtx[2][1] + g_model_mtx[3][1];
                me_out.cam_z = mox * g_model_mtx[0][2] + moy * g_model_mtx[1][2] + moz * g_model_mtx[2][2] + g_model_mtx[3][2];
                me_out.mean_w = sum_w * inv_n;
                if (addr >= 0x00360000u) {
                    me_out.vtx_key = geom_hash | 0x8000000000000000ull;
                }
            }
            if (g_bridge_render_sample) {
                ++g_bridge_render_vtx_count;
                if (g_bridge_render_vtx_count <= 24 && v0_idx >= 0 && v0_idx < 32 &&
                    addr + 16 <= 0x00800000u) {
                    const auto& first = g_rsp_vtx[v0_idx];
                    renderTrace19("[BridgeRenderVtx F%d #%u] pc=0x%06X depth=%d "
                           "src=0x%06X count=%d dst0=%d lastMtxPC=0x%06X "
                           "firstClip=(%.2f,%.2f,%.2f,%.2f) firstScreen=(%.1f,%.1f)\n",
                           g_dl_frame_idx, g_bridge_render_vtx_count, pc - 8, depth,
                           addr, n, v0_idx, g_bridge_last_matrix_pc,
                           first.x,first.y,first.z,first.w,first.sx,first.sy);
                }
            }
        } else if (op == 0xB4) {
            // Fast3D normally defines B4 as G_RDPHALF_1, not a matrix restore.
            // Keep the historical behavior by default; test disabling it only.
            ++g_iso_b4_total;
            if (g_model_sp > 0) ++g_iso_b4_stack;
            static const bool iso_b4_noop = std::getenv("CRUISN_B4_NOOP") != nullptr;
            if (!iso_b4_noop && g_model_sp > 0) {
                memcpy(g_model_mtx, g_model_stack[g_model_sp - 1], sizeof(g_model_mtx));
                update_mvp();
            }
        } else if (op == 0xBB || op == 0xF9) {

            // Safe swallow for unsupported Midway sync/texture state flags

        } else if (op == 0xBF) { // G_TRI1
            int i0 = ((w1 >> 16) & 0xFF) / 10;
            int i1 = ((w1 >> 8)  & 0xFF) / 10;
            int i2 = (w1 & 0xFF) / 10;
            static uint32_t last_dbg_cb = 0;
            static uint32_t last_dbg_timg = 0;
            static int timg_tri_logs = 0;
            uint32_t cur_cb = (uint32_t)MEM_W(0, E9_BIND_A992E97CF17029CEDCF8);
            static bool williams_logged = false;
            if (cur_cb != last_dbg_cb) {
                last_dbg_cb = cur_cb;
                dbg_tri_logs = 0;
            } else if (cur_cb == E9_BIND_B9C96801F045444D1B2D && !williams_logged && g_tiles[active_tile].fmt == 0) {
                williams_logged = true;
                dbg_tri_logs = 0;
                renderTrace19("  === [Williams Logo Start Detected] ===\n");
            }
            if (g_timg_addr != last_dbg_timg) {
                last_dbg_timg = g_timg_addr;
                timg_tri_logs = 0;
            }
            if (dbg_tri_logs < 64) {
                timg_tri_logs++;
                dbg_tri_logs++;
                renderTrace19("  [StateTri pc=0x%08X #%d] v=(%d,%d,%d) screen=(%.1f,%.1f)-(%.1f,%.1f)-(%.1f,%.1f) uv=(%.1f,%.1f)-(%.1f,%.1f)-(%.1f,%.1f) uls=(%d,%d) lrs=(%d,%d) line=%d mask=(%d,%d) cms=(%d,%d) fmt=%d siz=%d timg=0x%06X w=%d\n",
                       cur_cb, dbg_tri_logs, i0, i1, i2,
                       g_rsp_vtx[i0].sx, g_rsp_vtx[i0].sy,
                       g_rsp_vtx[i1].sx, g_rsp_vtx[i1].sy,
                       g_rsp_vtx[i2].sx, g_rsp_vtx[i2].sy,
                       g_rsp_vtx[i0].s, g_rsp_vtx[i0].t,
                       g_rsp_vtx[i1].s, g_rsp_vtx[i1].t,
                       g_rsp_vtx[i2].s, g_rsp_vtx[i2].t,
                       g_tiles[active_tile].uls, g_tiles[active_tile].ult,
                       g_tiles[active_tile].lrs, g_tiles[active_tile].lrt,
                       g_tiles[active_tile].line,
                       g_tiles[active_tile].masks, g_tiles[active_tile].maskt,
                       g_tiles[active_tile].cms, g_tiles[active_tile].cmt,
                       g_tiles[active_tile].fmt, g_tiles[active_tile].siz,
                       g_timg_addr, g_timg_width);
                (void)(diagnostics19 ? fflush(stdout) : 0);
            }
            if (false) {
                renderTrace19("  [TriDbg %d] idx=(%d,%d,%d) screen=(%.1f,%.1f)-(%.1f,%.1f)-(%.1f,%.1f) uv=(%.1f,%.1f)-(%.1f,%.1f) fmt=%d siz=%d timg=0x%06X\n",
                       dbg_tri_logs, i0, i1, i2,
                       g_rsp_vtx[i0].sx, g_rsp_vtx[i0].sy,
                       g_rsp_vtx[i1].sx, g_rsp_vtx[i1].sy,
                       g_rsp_vtx[i2].sx, g_rsp_vtx[i2].sy,
                       g_rsp_vtx[i0].s, g_rsp_vtx[i0].t,
                       g_rsp_vtx[i2].s, g_rsp_vtx[i2].t,
                       g_tiles[active_tile].fmt, g_tiles[active_tile].siz, g_timg_addr);
                (void)(diagnostics19 ? fflush(stdout) : 0);
            }
            draw_rsp_tri(rdram, i0, i1, i2, active_tile);
        } else if (op == 0xB6) { // G_CLEARGEOMETRYMODE
            g_geometry_mode &= ~w1;
        } else if (op == 0xB7) { // G_SETGEOMETRYMODE
            g_geometry_mode |= w1;
        } else if (op == 0xB9) { // G_SETOTHERMODE_L
            uint32_t shift = (w0 >> 8) & 0xFF;
            uint32_t len   = w0 & 0xFF;
            uint32_t mask  = ((len >= 32) ? 0xFFFFFFFFu : ((1u << len) - 1u)) << shift;
            g_othermode_l = (g_othermode_l & ~mask) | (w1 & mask);
        } else if (op == 0xBA) { // G_SETOTHERMODE_H
            uint32_t shift = (w0 >> 8) & 0xFF;
            uint32_t len   = w0 & 0xFF;
            uint32_t mask  = ((len >= 32) ? 0xFFFFFFFFu : ((1u << len) - 1u)) << shift;
            g_othermode_h = (g_othermode_h & ~mask) | (w1 & mask);
        } else if (op == 0xFF) { // G_SETCIMG
            g_cimg_addr = resolve_rsp_addr(w1);
        } else if (op == 0xFD) { // G_SETTIMG
            g_timg_fmt   = (w0 >> 21) & 0x07;
            g_timg_siz   = (w0 >> 19) & 0x03;
            g_timg_width = (w0 & 0x0FFF) + 1;
            g_timg_addr  = resolve_rsp_addr(w1);
        } else if (op == 0xF5) { // G_SETTILE
            int t = (w1 >> 24) & 0x07;
            g_tiles[t].fmt    = (w0 >> 21) & 0x07;
            g_tiles[t].siz    = (w0 >> 19) & 0x03;
            g_tiles[t].line   = (w0 >> 9)  & 0x01FF;
            g_tiles[t].tmem   = w0 & 0x01FF;
            g_tiles[t].pal    = (w1 >> 20) & 0x0F;
            g_tiles[t].cmt    = (w1 >> 18) & 0x03;
            g_tiles[t].maskt  = (w1 >> 14) & 0x0F;
            g_tiles[t].shiftt = (w1 >> 10) & 0x0F;
            g_tiles[t].cms    = (w1 >> 8)  & 0x03;
            g_tiles[t].masks  = (w1 >> 4)  & 0x0F;
            g_tiles[t].shifts = (w1 >> 0)  & 0x0F;
            if (t == 0) active_tile = 0;
        } else if (op == 0xF2) { // G_SETTILESIZE
            int t = (w1 >> 24) & 0x07;
            g_tiles[t].uls = (w0 >> 12) & 0x0FFF;
            g_tiles[t].ult = w0 & 0x0FFF;
            g_tiles[t].lrs = (w1 >> 12) & 0x0FFF;
            g_tiles[t].lrt = w1 & 0x0FFF;
            active_tile = t;
        } else if (op == 0xF4) { // G_LOADTILE
            int t   = (w1 >> 24) & 0x07;
            int uls = (w0 >> 12) & 0x0FFF;
            int ult = w0 & 0x0FFF;
            int lrs = (w1 >> 12) & 0x0FFF;
            int lrt = w1 & 0x0FFF;
            g_tiles[t].uls = uls;
            g_tiles[t].ult = ult;
            g_tiles[t].lrs = lrs;
            g_tiles[t].lrt = lrt;
            g_tiles[0].uls = uls;
            g_tiles[0].ult = ult;
            g_tiles[0].lrs = lrs;
            g_tiles[0].lrt = lrt;
            int u0 = uls >> 2, v0_t = ult >> 2;
            int u1 = lrs >> 2, v1_t = lrt >> 2;
            int w_tex = std::max(1, u1 - u0 + 1);
            int h_tex = std::max(1, v1_t - v0_t + 1);
            uint32_t dst_tmem = (g_tiles[t].tmem * 8) & 0xFFFu;
            uint32_t dst_row_bytes = g_tiles[t].line * 8;
            if (dst_row_bytes == 0) {
                uint32_t raw_rb = (g_timg_siz == 2) ? (w_tex * 2) :
                                  (g_timg_siz == 1) ? w_tex :
                                  (g_timg_siz == 0) ? ((w_tex + 1) / 2) : (w_tex * 4);
                dst_row_bytes = (raw_rb + 7u) & ~7u;
            }
            for (int row = 0; row < h_tex && row < 256; ++row) {
                uint32_t src_row_off = 0;
                uint32_t copy_bytes = 0;
                if (g_timg_siz == 2) {
                    src_row_off = ((v0_t + row) * g_timg_width + u0) * 2;
                    copy_bytes = w_tex * 2;
                } else if (g_timg_siz == 1) {
                    src_row_off = (v0_t + row) * g_timg_width + u0;
                    copy_bytes = w_tex;
                } else if (g_timg_siz == 0) {
                    src_row_off = ((v0_t + row) * g_timg_width + u0) / 2;
                    copy_bytes = (w_tex + 1) / 2;
                } else {
                    src_row_off = ((v0_t + row) * g_timg_width + u0) * 4;
                    copy_bytes = w_tex * 4;
                }
                if (copy_bytes > 4096) copy_bytes = 4096;
                for (uint32_t b = 0; b < copy_bytes && (g_timg_addr + src_row_off + b) < 0x00800000u; ++b) {
                    g_tmem[(dst_tmem + row * dst_row_bytes + b) & 0xFFFu] =
                        (uint8_t)MEM_BU(src_row_off + b, E9_BIND_AE056E11E2EC996FFA95 | g_timg_addr);
                }
            }
        } else if (op == 0xF3) { // G_LOADBLOCK
            int t   = (w1 >> 24) & 0x07;
            g_tiles[0].uls = 0;
            g_tiles[0].ult = 0;
            g_tiles[0].lrs = -1;
            g_tiles[0].lrt = -1;
            int uls = (w0 >> 12) & 0x0FFF;
            int lrs = (w1 >> 12) & 0x0FFF;
            int n_texels = std::max(1, lrs - uls + 1);
            uint8_t load_siz = g_tiles[t].siz;
            int bytes_to_copy = n_texels * 2;
            int src_byte_off = uls * 2;
            if (load_siz == 1) { bytes_to_copy = n_texels; src_byte_off = uls; }
            else if (load_siz == 0) { bytes_to_copy = (n_texels + 1) / 2; src_byte_off = uls / 2; }
            else if (load_siz == 3) { bytes_to_copy = n_texels * 4; src_byte_off = uls * 4; }
            if (bytes_to_copy > 4096) bytes_to_copy = 4096;
            uint32_t dst_tmem = (g_tiles[t].tmem * 8) & 0xFFFu;
            for (int b = 0; b < bytes_to_copy && (g_timg_addr + src_byte_off + b) < 0x00800000u; ++b) {
                g_tmem[(dst_tmem + b) & 0xFFFu] = (uint8_t)MEM_BU(src_byte_off + b, E9_BIND_AE056E11E2EC996FFA95 | g_timg_addr);
            }
            static int glyph_dumped = 0;
            if (glyph_dumped < 2) {
                glyph_dumped++;
                renderTrace19("  [GlyphDbg %d] addr=0x%06X bytes=%d (13 rows x 16 bytes):\n", glyph_dumped, g_timg_addr, bytes_to_copy);
                for (int r = 0; r < 13; ++r) {
                    renderTrace19("    row %02d: ", r);
                    for (int c = 0; c < 16; ++c) {
                        renderTrace19("%02X ", g_tmem[(dst_tmem + r * 16 + c) & 0xFFFu]);
                    }
                    renderTrace19("\n");
                }
                (void)(diagnostics19 ? fflush(stdout) : 0);
            }
        } else if (op == 0xF0) { // G_LOADTLUT
            int t   = (w1 >> 24) & 0x07;
            int uls = (w0 >> 12) & 0x0FFF;
            int lrs = (w1 >> 12) & 0x0FFF;
            int count = ((lrs - uls) >> 2) + 1;
            if (count < 1) count = 1;
            if (count > 256) count = 256;
            int tlut_base = (g_tiles[t].tmem >= 0x100) ? ((g_tiles[t].tmem - 0x100) & 0xFF) : 0;
            for (int c = 0; c < count && (g_timg_addr + c * 2) < 0x00800000u; ++c) {
                uint16_t val = (uint16_t)MEM_HU(c * 2, E9_BIND_AE056E11E2EC996FFA95 | g_timg_addr);
                g_tlut[(tlut_base + c) & 0xFF] = val;
                if (val != 0) g_tlut_loaded = true;
            }
            static int tlut_dumped = 0;
            if (tlut_dumped < 2) {
                tlut_dumped++;
                renderTrace19("  [TlutDbg %d] addr=0x%06X count=%d first 32 entries:\n    ", tlut_dumped, g_timg_addr, count);
                for (int c = 0; c < 32; ++c) {
                    renderTrace19("%04X%s", g_tlut[c], (c % 16 == 15) ? "\n    " : " ");
                }
                renderTrace19("\n");
                (void)(diagnostics19 ? fflush(stdout) : 0);
            }
        } else if (op == 0xF7) { // G_SETFILLCOLOR
            g_fill_color = (uint16_t)(w1 & 0xFFFFu);
        } else if (op == 0xFA) { // G_SETPRIMCOLOR
            uint8_t pr = (w1 >> 24) & 0xFF;
            uint8_t pg = (w1 >> 16) & 0xFF;
            uint8_t pb = (w1 >> 8)  & 0xFF;
            if (pr == 0x99 && pg == 0x99 && pb == 0x99) {
                pr = 255; pg = 255; pb = 255;
            }
            g_prim_r = pr; g_prim_g = pg; g_prim_b = pb;
            g_prim_a = w1 & 0xFF;
            g_prim_color = ((g_prim_r >> 3) << 11) | ((g_prim_g >> 3) << 6) | ((g_prim_b >> 3) << 1) | 1;
        } else if (op == 0xFB) { // G_SETENVCOLOR
            g_env_r = (w1 >> 24) & 0xFF;
            g_env_g = (w1 >> 16) & 0xFF;
            g_env_b = (w1 >> 8)  & 0xFF;
            g_env_a = w1 & 0xFF;
            g_env_color = ((g_env_r >> 3) << 11) | ((g_env_g >> 3) << 6) | ((g_env_b >> 3) << 1) | 1;
        } else if (op == 0xF8) { // G_SETFOGCOLOR
            g_fog_r = (w1 >> 24) & 0xFFu;
            g_fog_g = (w1 >> 16) & 0xFFu;
            g_fog_b = (w1 >> 8)  & 0xFFu;
            g_fog_a = w1 & 0xFFu;
        } else if (op == 0xFC) { // G_SETCOMBINE
            g_cc_a0  = (w0 >> 20) & 0x0F;
            g_cc_c0  = (w0 >> 15) & 0x1F;
            g_cc_Aa0 = (w0 >> 12) & 0x07;
            g_cc_Ac0 = (w0 >> 9)  & 0x07;
            g_cc_a1  = (w0 >> 5)  & 0x0F;
            g_cc_c1  = (w0 >> 0)  & 0x1F;
            g_cc_b0  = (w1 >> 28) & 0x0F;
            g_cc_b1  = (w1 >> 24) & 0x0F;
            g_cc_Aa1 = (w1 >> 21) & 0x07;
            g_cc_Ac1 = (w1 >> 18) & 0x07;
            g_cc_d0  = (w1 >> 15) & 0x07;
            g_cc_Ab0 = (w1 >> 12) & 0x07;
            g_cc_Ad0 = (w1 >> 9)  & 0x07;
            g_cc_d1  = (w1 >> 6)  & 0x07;
            g_cc_Ab1 = (w1 >> 3)  & 0x07;
            g_cc_Ad1 = (w1 >> 0)  & 0x07;

            bool rgb0_uses_tex = (g_cc_a0 == 1 || g_cc_a0 == 2 || g_cc_b0 == 1 || g_cc_b0 == 2 ||
                                  g_cc_c0 == 1 || g_cc_c0 == 2 || g_cc_c0 == 8 || g_cc_c0 == 9 ||
                                  g_cc_d0 == 1 || g_cc_d0 == 2);
            g_cc_uses_tex = rgb0_uses_tex;

            // Fix literal 1 (intended as 1.0 = G_ACMUX_1 = 6) in untextured combine modes (e.g. 0xFCFFFFFF 0xFFFCF279)
            if (!rgb0_uses_tex) {
                if (g_cc_Ad0 == 1) g_cc_Ad0 = 6;
                if (g_cc_Ad1 == 1) g_cc_Ad1 = 6;
                if (g_cc_d1  == 1) g_cc_d1  = 0;
            }
        } else if (op == 0xED) { // G_SETSCISSOR
            g_scissor_ulx = std::clamp(((int)((w0 >> 12) & 0xFFF)) >> 2, 0, 320);
            g_scissor_uly = std::clamp(((int)(w0 & 0xFFF)) >> 2, 0, 240);
            g_scissor_lrx = std::clamp(((int)((w1 >> 12) & 0xFFF)) >> 2, 0, 320);
            g_scissor_lry = std::clamp(((int)(w1 & 0xFFF)) >> 2, 0, 240);
        } else if (op == 0xE4 || op == 0xE5) { // G_TEXRECT / G_TEXRECTFLIP
            if (pc + 16 <= 0x00800000u) {
                uint32_t w3 = (uint32_t)MEM_W(4,  E9_BIND_AE056E11E2EC996FFA95 | pc);
                uint32_t w5 = (uint32_t)MEM_W(12, E9_BIND_AE056E11E2EC996FFA95 | pc);
                pc += 16;
                int lrx_fp = (w0 >> 12) & 0x0FFF;
                int lry_fp = w0 & 0x0FFF;
                int tile_i = (w1 >> 24) & 0x07;
                int ulx_fp = (w1 >> 12) & 0x0FFF;
                int uly_fp = w1 & 0x0FFF;
                int16_t s_fp = (int16_t)((w3 >> 16) & 0xFFFF);
                int16_t t_fp = (int16_t)(w3 & 0xFFFF);
                int16_t dsdx_fp = (int16_t)((w5 >> 16) & 0xFFFF);
                int16_t dtdy_fp = (int16_t)(w5 & 0xFFFF);
                const uint32_t z7c2b_top_before=z7c2b::capture.top(rdram);
                z7c2b::capture.probe_before(rdram,g_tmem,g_timg_addr,g_cimg_addr);
                draw_texrect(ulx_fp, uly_fp, lrx_fp, lry_fp, tile_i, s_fp, t_fp, dsdx_fp, dtdy_fp, op == 0xE5);
                z7c2b::capture.probe_after(rdram,g_timg_addr,g_cimg_addr);
                if(z7c2b::capture.active) z7c2b::capture.event({pc-24,w0,w1,w3,w5,g_timg_addr,g_cimg_addr,g_othermode_h,z7c2b_top_before,z7c2b::capture.top(rdram)});
            }
        } else if (op == 0xF6) { // G_FILLRECT
            if (g_cimg_addr >= 0x00100000u) {
                int lrx = ((w0 >> 12) & 0xFFF) >> 2;
                int lry = ((w0 >> 0)  & 0xFFF) >> 2;
                int ulx = ((w1 >> 12) & 0xFFF) >> 2;
                int uly = ((w1 >> 0)  & 0xFFF) >> 2;
                if (ulx < 0) ulx = 0; if (uly < 0) uly = 0;
                if (lrx >= 320) lrx = 319; if (lry >= 240) lry = 239;
                const bool is_black_overscan_bar =
                    (qol::g_settings.aspect_mode == qol::ASPECT_16_9) &&
                    ((g_fill_color & 0xFFFEu) == 0u) &&
                    ((ulx <= 4 && lrx <= 24) || (ulx >= 296 && lrx >= 316));
                if (!is_black_overscan_bar) {
                    float fr = (((g_fill_color >> 11) & 0x1F) * 255 / 31) / 255.0f;
                    float fg = (((g_fill_color >> 6)  & 0x1F) * 255 / 31) / 255.0f;
                    float fb = (((g_fill_color >> 1)  & 0x1F) * 255 / 31) / 255.0f;
                    glr::DrawCmd cmd{};
                    cmd.mvp_idx = -1;
                    const bool wide_fill = (!glr::g_bridge.frame_has_3d_persp) || (ulx <= 16 && lrx >= 304);
                    cmd.space_mode = wide_fill ? glr::SPACE_2D_FILL : glr::SPACE_2D_HUD;
                    cmd.sc_ulx = g_scissor_ulx; cmd.sc_uly = g_scissor_uly;
                    cmd.sc_lrx = g_scissor_lrx; cmd.sc_lry = g_scissor_lry;
                    cmd.is_fillrect = 1;
                    float x0 = (float)ulx, y0 = (float)uly, x1 = (float)(lrx + 1), y1 = (float)(lry + 1);
                    glr::g_bridge.working->push_quad(
                        cmd,
                        glr::GlVertex{x0, y0, 0.0f, 1.0f, 0, 0, fr, fg, fb, 1.0f},
                        glr::GlVertex{x1, y0, 0.0f, 1.0f, 0, 0, fr, fg, fb, 1.0f},
                        glr::GlVertex{x1, y1, 0.0f, 1.0f, 0, 0, fr, fg, fb, 1.0f},
                        glr::GlVertex{x0, y1, 0.0f, 1.0f, 0, 0, fr, fg, fb, 1.0f});
                }
                for (int y = uly; y <= lry; ++y) {
                    for (int x = ulx; x <= lrx; ++x) {
                        MEM_H(0, E9_BIND_AE056E11E2EC996FFA95 | (g_cimg_addr + (y * 320 + x) * 2)) = (int16_t)g_fill_color;
                    }
                }
            }
        }
    }
}

extern "C" void stage99z4_audio_close();
extern "C" void stage99z4_audio_set_paused(bool paused);

// Save-safe live Unlockables on Segment 3 menus:
// - All 14 Tracks (0x80150590 / 0x8004722C + 0x800411F8 secret slots)
// - Faster Cars / All 4 Paint & Speed Upgrade Levels (0x8015056C)
// - Secret Vehicles via native N64 0x000E trigger (0x80047718 -> real name, specs, & 4 paints!)
// Never touches EEPROM or Controller Pak bytes!
static std::atomic<bool> g_secret_cars_page{false};
static std::atomic<bool> g_secret_tracks_page{false};
static std::atomic<bool> g_inject_secret_car_combo{false};
static std::atomic<int>  g_menu_hint_screen{0};  // 0=none, 1=Car Select, 2=Track Select

static void apply_menu_secret_unlocks(uint8_t* rdram) {
    static bool upgrades_boosted = false;
    static int32_t saved_car_levels[7] = {0, 0, 0, 0, 0, 0, 0};
    static bool tracks_boosted = false;
    static uint32_t saved_track_mask = 0u;

    const uint32_t cur_cb = (g_active_overlay_seg == 3)
        ? (uint32_t)MEM_W(0, E9_BIND_A992E97CF17029CEDCF8) : 0u;
    const bool on_car_select   = (g_active_overlay_seg == 3 && cur_cb == 0x8002BDE8u);
    const bool on_track_select = (g_active_overlay_seg == 3 && cur_cb == 0x80029D6Cu);

    const bool allow_tracks      = qol::g_settings.unlock_tracks;
    const bool allow_upgrades    = qol::g_settings.unlock_upgrades;
    const bool allow_secret_cars = qol::g_settings.unlock_secret_cars;

    if (!allow_secret_cars) g_secret_cars_page.store(false, std::memory_order_relaxed);
    if (!allow_tracks) g_secret_tracks_page.store(false, std::memory_order_relaxed);

    if (on_car_select && (allow_upgrades || allow_secret_cars)) g_menu_hint_screen.store(1, std::memory_order_relaxed);
    else if (on_track_select && allow_tracks) g_menu_hint_screen.store(2, std::memory_order_relaxed);
    else g_menu_hint_screen.store(0, std::memory_order_relaxed);

    // Unlock all 4 paint/upgrade levels (0..3, including Blue car & Level 5 upgrades!) ONLY
    // while on Car Select, then restore real career values immediately on exit (100% save-safe!).
    if (on_car_select && allow_upgrades) {
        if (!upgrades_boosted) {
            for (int i = 0; i < 7; ++i) {
                saved_car_levels[i] = MEM_W(i * 4, 0x8015056Cu);
            }
            upgrades_boosted = true;
        }
        for (int i = 0; i < 7; ++i) {
            MEM_W(i * 4, 0x8015056Cu) = 3;
        }
    } else if (upgrades_boosted) {
        for (int i = 0; i < 7; ++i) {
            MEM_W(i * 4, 0x8015056Cu) = saved_car_levels[i];
        }
        upgrades_boosted = false;
    }

    // Unlock all 14 tracks (bits 0..13 = 0x3FFF: all career-locked + all 4 secret tracks)
    // ONLY while on Track Select so every track is bright, selectable, and playable, then
    // restore the real career bitmask immediately on exit (100% save-safe!).
    if (on_track_select && allow_tracks) {
        if (!tracks_boosted) {
            saved_track_mask = (uint32_t)MEM_W(0, 0x80150590u);
            tracks_boosted = true;
        }
        MEM_W(0, 0x80150590u) = 0x00003FFFu;
        MEM_W(0, 0x8004722Cu) = 0x00003FFFu;
    } else if (tracks_boosted) {
        MEM_W(0, 0x80150590u) = (int32_t)saved_track_mask;
        if (g_active_overlay_seg == 3) {
            MEM_W(0, 0x8004722Cu) = (int32_t)saved_track_mask;
        }
        tracks_boosted = false;
    }

    // Trigger Cruis'n USA's native N64 secret-vehicle button combo (C-Up+C-Down+C-Left = 0x000E)
    // while actively browsing Car Select (state 0x80047708 == 2). This engages the game's own
    // 0x80047718 flag so ATV, School Bus, and Police Car show their official nameplates,
    // official spec sheets, and all 4 paint/speed upgrade levels!
    const bool secret_car_browsing = on_car_select && allow_secret_cars &&
        g_secret_cars_page.load(std::memory_order_relaxed) &&
        (MEM_W(0, 0x80047708u) == 2);
    g_inject_secret_car_combo.store(secret_car_browsing, std::memory_order_relaxed);

    if (g_active_overlay_seg != 3) return;

    const bool show_secret_tracks = allow_tracks && g_secret_tracks_page.load(std::memory_order_relaxed);

    // Secret Tracks table at 0x800411F8 (12 x 28-byte slots): verify invariant secret IDs {11, 1, 0, 13}
    if ((uint32_t)MEM_W(0 * 28 + 8, 0x800411F8u) == 11u &&
        (uint32_t)MEM_W(3 * 28 + 8, 0x800411F8u) == 1u &&
        (uint32_t)MEM_W(6 * 28 + 8, 0x800411F8u) == 0u &&
        (uint32_t)MEM_W(9 * 28 + 8, 0x800411F8u) == 13u) {
        MEM_W(0 * 28 + 4, 0x800411F8u) = show_secret_tracks ? 11 : 4;  // Indiana <-> Beverly Hills
        MEM_W(3 * 28 + 4, 0x800411F8u) = show_secret_tracks ? 1  : 8;  // San Francisco <-> Grand Canyon
        MEM_W(6 * 28 + 4, 0x800411F8u) = show_secret_tracks ? 0  : 2;  // Golden Gate Park <-> US 101
        MEM_W(9 * 28 + 4, 0x800411F8u) = show_secret_tracks ? 13 : 6;  // Washington D.C. <-> Death Valley
    }
}

extern "C" void hle_submit_frame(uint8_t* rdram, recomp_context* ctx) {
    if (qol::g_menu_open.load(std::memory_order_acquire) && g_running) {
        stage99z4_audio_set_paused(true);
        bool jukebox_took_over = false;
        bool audio_unpaused = false;
        int32_t saved_song = -1;
        int cur_track_idx = -1;
        uint32_t cur_dur_ms = 135000u;
        auto track_start_tp = std::chrono::steady_clock::now();
        auto next_tick = std::chrono::steady_clock::now();

        auto call_music = [&](void (*fn)(uint8_t*, recomp_context*), int32_t arg0) {
            if (!stage92b_armed()) return;
            recomp_context jctx = *ctx;
            jctx.f_odd = &jctx.f0.u32h;
            jctx.r29 = S32((uint32_t)ctx->r29 - 0x40u);
            jctx.r4 = arg0;
            fn(rdram, &jctx);
        };

        auto start_track = [&](int idx, bool is_auto_advance) {
            if (!stage92b_armed()) return;
            idx = std::clamp(idx, 0, qol::kJukeboxTrackCount - 1);
            int seq_id = qol::kJukeboxTracks[idx].seq_id;
            if (!jukebox_took_over) {
                saved_song = MEM_W(0, 0x801625E4u);
                jukebox_took_over = true;
            }
            call_music(func_8011F83C, seq_id);
            call_music(func_8011F780, 0);
            cur_track_idx = idx;
            cur_dur_ms = qol::JukeboxState::effective_track_duration_ms(idx);
            track_start_tp = std::chrono::steady_clock::now();
            qol::g_jukebox.playing_idx.store(idx, std::memory_order_relaxed);
            qol::g_jukebox.duration_ms.store(cur_dur_ms, std::memory_order_relaxed);
            qol::g_jukebox.elapsed_ms.store(0u, std::memory_order_relaxed);
            qol::g_jukebox.playing.store(true, std::memory_order_relaxed);
            if (is_auto_advance) {
                qol::g_jukebox.auto_sync_idx.store(idx, std::memory_order_release);
            }
            if (!audio_unpaused) {
                stage99z4_audio_set_paused(false);
                audio_unpaused = true;
                next_tick = std::chrono::steady_clock::now();
            }
            std::fprintf(stderr, "[Jukebox] %s #%02d: %s (seq=%d, dur=%us, mode=%s)\n",
                         is_auto_advance ? "Auto-Next" : "Playing",
                         idx + 1, qol::kJukeboxTracks[idx].title, seq_id,
                         cur_dur_ms / 1000u,
                         qol::g_jukebox.album_mode.load(std::memory_order_relaxed) ? "ALBUM" : "REPEAT");
            std::fflush(stderr);
        };

        while (qol::g_menu_open.load(std::memory_order_acquire) && g_running) {
            const bool jb_open = qol::g_jukebox.active.load(std::memory_order_acquire);
            if (!jb_open) {
                if (audio_unpaused) {
                    if (jukebox_took_over && qol::g_jukebox.playing.load(std::memory_order_relaxed)) {
                        call_music(func_8011F894, 0);
                        qol::g_jukebox.playing.store(false, std::memory_order_relaxed);
                        qol::g_jukebox.playing_idx.store(-1, std::memory_order_relaxed);
                        qol::g_jukebox.elapsed_ms.store(0u, std::memory_order_relaxed);
                    }
                    cur_track_idx = -1;
                    stage99z4_audio_set_paused(true);
                    audio_unpaused = false;
                }
                SDL_Delay(8);
                continue;
            }

            int cmd = qol::g_jukebox.pending_cmd.exchange(0, std::memory_order_acq_rel);
            if (cmd == 1 && stage92b_armed()) {
                start_track(qol::g_jukebox.pending_idx.load(std::memory_order_relaxed), false);
            } else if (cmd == 2 && stage92b_armed()) {
                call_music(func_8011F894, 0);
                qol::g_jukebox.playing.store(false, std::memory_order_relaxed);
                qol::g_jukebox.playing_idx.store(-1, std::memory_order_relaxed);
                qol::g_jukebox.elapsed_ms.store(0u, std::memory_order_relaxed);
                cur_track_idx = -1;
            }

            if (audio_unpaused && stage92b_armed()) {
                auto now = std::chrono::steady_clock::now();
                if (cur_track_idx >= 0 && qol::g_jukebox.playing.load(std::memory_order_relaxed)) {
                    uint32_t el_ms = static_cast<uint32_t>(
                        std::chrono::duration_cast<std::chrono::milliseconds>(now - track_start_tp).count());
                    qol::g_jukebox.elapsed_ms.store(el_ms, std::memory_order_relaxed);
                    if (el_ms >= cur_dur_ms) {
                        if (qol::g_jukebox.album_mode.load(std::memory_order_relaxed)) {
                            int next_idx = (cur_track_idx + 1) % qol::kJukeboxTrackCount;
                            start_track(next_idx, true);
                        } else {
                            track_start_tp = now;
                            qol::g_jukebox.elapsed_ms.store(0u, std::memory_order_relaxed);
                        }
                    }
                }
                if (now >= next_tick) {
                    call_music(func_8011F780, 0);
                    stage92b_pump(rdram, ctx);
                    next_tick += std::chrono::microseconds(16667);
                    if (now - next_tick > std::chrono::milliseconds(60)) {
                        next_tick = now + std::chrono::microseconds(16667);
                    }
                } else {
                    SDL_Delay(2);
                }
            } else {
                SDL_Delay(8);
            }
        }

        if (!g_running) { stage99z4_audio_close(); exit(0); }

        if (jukebox_took_over && stage92b_armed()) {
            call_music(func_8011F894, 0);
            if (saved_song >= 159 && saved_song <= 172) {
                call_music(func_8011F83C, saved_song);
                call_music(func_8011F780, 0);
            }
            qol::g_jukebox.playing.store(false, std::memory_order_relaxed);
            qol::g_jukebox.playing_idx.store(-1, std::memory_order_relaxed);
            qol::g_jukebox.elapsed_ms.store(0u, std::memory_order_relaxed);
        }
        stage99z4_audio_set_paused(false);
    }
    if (!g_running) { stage99z4_audio_close(); exit(0); }
    apply_menu_secret_unlocks(rdram);
    const auto y3_enter=Y3Clock::now();
    static thread_local auto y3_prev=y3_enter;
    static thread_local unsigned y3_n=0,y3_gap_n=0,y3_dc_n=0,y3_ac_n=0;
    static thread_local unsigned y4_paced=0,y4_requested=0;
    static thread_local double y3_gap=0,y3_ds=0,y3_dc=0,y3_as=0,y3_ac=0,y3_ss=0,y3_ts=0;
    static thread_local unsigned long long y3_tris=0,y3_rects=0;
    if(y3_enter!=y3_prev){y3_gap+=y3_ms(y3_prev,y3_enter);++y3_gap_n;}
    y3_prev=y3_enter; y3_tri=y3_rect=0;
    double y3_draw=0,y3_draw_cpu=-1;

    int32_t slot = MEM_W(0, E9_BIND_F554182867A2C2F77538);
    if (slot < 0 || slot > 2) slot = 0;
    uint32_t slot_base = E9_BIND_C3A2CE79B7FA537F488A + (uint32_t)slot * 0x30u;

    uint32_t dl_start = (uint32_t)MEM_W(0x00, slot_base);
    uint32_t dl_end   = (uint32_t)MEM_W(0, E9_BIND_B033CB2C4EEDF672856B);

    static int fb_idx = 0;
    uint32_t fb_addr = (uint32_t)MEM_W(fb_idx * 4, E9_BIND_14E9F7F533901751D050);
    if ((fb_addr & 0x00FFFFFFu) < 0x00100000u) {
        fb_addr = E9_BIND_81A0343F5835EF2CA921;
    }
    g_rsp_segments[2] = fb_addr & 0x00FFFFFFu;
    g_cimg_addr = fb_addr & 0x00FFFFFFu;

    static int frame_log = 0;
    static uint32_t prev_state_cb = 0;
    uint32_t cur_state_cb = (uint32_t)MEM_W(0, E9_BIND_A992E97CF17029CEDCF8);
    bool cb_changed = (cur_state_cb != prev_state_cb);
    if (cb_changed) {
        printf("[StateChange] Frame %d: state_cb 0x%08X -> 0x%08X (seg=%u)\n", frame_log + 1, prev_state_cb, cur_state_cb, (uint32_t)MEM_W(0, E9_BIND_F88A31B1B5CEB7970F7D));
        fflush(stdout);
        prev_state_cb = cur_state_cb;
    }
    if (frame_log++ < 20 || (frame_log % 60 == 0) || cb_changed) {
        uint32_t state_cb = (uint32_t)MEM_W(0, E9_BIND_A992E97CF17029CEDCF8);
        uint32_t cur_seg  = (uint32_t)MEM_W(0, E9_BIND_F88A31B1B5CEB7970F7D);
        printf("[Frame %d] slot=%d DL=0x%08X..0x%08X (%u cmds) state_pc=0x%08X seg=%u fb=0x%08X\n",
               frame_log, slot, dl_start, dl_end, (dl_end - dl_start) / 8, state_cb, cur_seg, fb_addr);
        fflush(stdout);
    }

    z7c2b::capture.start(rdram,(uint32_t)frame_log,cur_state_cb,
        (uint32_t)MEM_W(0,E9_BIND_0750E8B5778C2F168064),fb_addr & 0x00FFFFFFu,dl_start,dl_end);

    // Read-only memory captures to locate the true countdown storage and
    // distinguish a stalled game clock from a HUD redraw problem.
    // Only active with CRUISN_RACE_TIMER_MEMORY_SNAPSHOT=1.
    static const bool timer_mem_capture =
        std::getenv("CRUISN_RACE_TIMER_MEMORY_SNAPSHOT") != nullptr;
    static unsigned timer_race_frame = 0;
    if (timer_mem_capture && cur_state_cb == E9_BIND_AC6DF3689325A1898E07 &&
        (uint32_t)MEM_W(0, E9_BIND_0750E8B5778C2F168064) == 2u) {
        ++timer_race_frame;
        static const unsigned capture_frames[] = {1, 45, 120, 300, 650};
        static const char* capture_names[] = {
            "timer_clock_F001.bin", "timer_clock_F045.bin",
            "timer_clock_F120.bin", "timer_clock_F300.bin",
            "timer_clock_F650.bin"
        };
        for (unsigned i = 0; i < 5; ++i) {
            if (timer_race_frame != capture_frames[i]) continue;
            FILE* file = std::fopen(capture_names[i], "wb");
            const size_t bytes_available = g_rdram ? g_rdram->size() : 0;
            const size_t bytes_to_write = bytes_available < 8388608u ? bytes_available : 8388608u;
            size_t bytes_written = 0;
            if (file) {
                bytes_written = std::fwrite(g_rdram->data(), 1, bytes_to_write, file);
                std::fclose(file);
            }
            printf("[TimerMemSnap] raceFrame=%u renderFrame=%d "
                   "gameSubmitted=%u viTicks=%llu file=%s bytes=%zu status=%s\n",
                   timer_race_frame, frame_log,
                   (unsigned)MEM_W(0, E9_BIND_0C7AD7FAF67F5D994CDD),
                   (unsigned long long)g_timer_vi_ticks.load(std::memory_order_relaxed),
                   capture_names[i], bytes_written,
                   (file && bytes_written == bytes_to_write && bytes_to_write == 8388608u)
                       ? "ok" : "error");
            fflush(stdout);
        }
    }

    // The racing overlay reads/writes car XYZ at 0x80046FA0 + racer*160,
    // and keeps per-racer route records at 0x8013F9B8 + racer*40.
    // Those locations are identified from seg2_func_80031754 / 80034B64.
    // Capture immediately before interpreting the frame's display list.
    if (g_racesim_trace_enabled && (uint32_t)MEM_W(0, E9_BIND_0750E8B5778C2F168064) == 2u &&
        (frame_log % 15) == 0) {
        const int last_racer_index = (int)MEM_W(0, E9_BIND_35626A6DF3140345BD2D);
        int shown = (last_racer_index >= 0 && last_racer_index < 8) ? (last_racer_index + 1) : 1;
        auto read_race_float = [&](uint32_t addr) -> float {
            uint32_t bits = (uint32_t)MEM_W(0, addr);
            float value = 0.0f;
            std::memcpy(&value, &bits, sizeof(value));
            return value;
        };
        printf("[RaceSim F%d] lastRacerIndex=%d shown=%d mode=0x%08X\n",
               frame_log, last_racer_index, shown, cur_state_cb);
        for (int i = 0; i < shown; ++i) {
            uint32_t car = E9_BIND_62D5E763F139B510B369 + (uint32_t)i * 160u;
            uint32_t checkpoint = E9_BIND_2904153E1039A78593AB + (uint32_t)i * 40u;
            float x = read_race_float(car);
            float y = read_race_float(car + 4u);
            float z = read_race_float(car + 8u);
            float a = read_race_float(car + 12u);
            float b = read_race_float(car + 16u);
            float c = read_race_float(car + 20u);
            int32_t seg0 = MEM_W(0, checkpoint);
            int32_t seg1 = MEM_W(4, checkpoint);
            float distance_field = read_race_float(checkpoint + 8u);
            // The game indexes 44-byte course entries using the first index;
            // fields +8/+20 are compared with horizontal car position.
            if (seg0 >= 0 && seg0 < 2048) {
                uint32_t entry = E9_BIND_A99EC7E60BBC3CA35846 + (uint32_t)seg0 * 44u;
                printf("[RaceCar F%d i=%d] xyz=(%.2f,%.2f,%.2f) aux=(%.2f,%.2f,%.2f) "
                       "route=(first=%d,span=%d,f8=%.2f) routeEntryXZ=(%.2f,%.2f)\n",
                       frame_log, i, x, y, z, a, b, c, seg0, seg1, distance_field,
                       read_race_float(entry + 8u), read_race_float(entry + 20u));
            } else {
                printf("[RaceCar F%d i=%d] xyz=(%.2f,%.2f,%.2f) aux=(%.2f,%.2f,%.2f) "
                       "route=(first=%d,span=%d,f8=%.2f) routeEntryXZ=(unavailable)\n",
                       frame_log, i, x, y, z, a, b, c, seg0, seg1, distance_field);
            }
        }
        fflush(stdout);
    }

    // Diagnostic only: record the car and the route-table bytes around the
    // reproducible (-92k, -61k) bridge transition. No gameplay memory is changed.
    // Values at entry +8 and +20 have known horizontal-coordinate uses in
    // seg2_func_80031754. Other offsets are deliberately left uninterpreted.
    if (g_course_window_trace_enabled &&
        (uint32_t)MEM_W(0, E9_BIND_0750E8B5778C2F168064) == 2u && (frame_log % 5) == 0) {
        auto course_float = [&](uint32_t address) -> float {
            uint32_t bits = (uint32_t)MEM_W(0, address);
            float value;
            std::memcpy(&value, &bits, sizeof(value));
            return value;
        };
        const float x = course_float(E9_BIND_62D5E763F139B510B369);
        const float y = course_float(E9_BIND_87234172386DDCB56DAC);
        const float z = course_float(E9_BIND_390BB83F4A5A83A23F0C);
        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            x >= -115000.0f && x <= -80000.0f &&
            z >= -90000.0f && z <= -50000.0f) {
            const int32_t first = (int32_t)MEM_W(0, E9_BIND_2904153E1039A78593AB);
            const int32_t span  = (int32_t)MEM_W(4, E9_BIND_2904153E1039A78593AB);
            static bool prev_valid = false;
            static float prev_x = 0.0f, prev_y = 0.0f, prev_z = 0.0f;
            const float dx = prev_valid ? x - prev_x : 0.0f;
            const float dy = prev_valid ? y - prev_y : 0.0f;
            const float dz = prev_valid ? z - prev_z : 0.0f;
            const float step = std::sqrt(dx * dx + dy * dy + dz * dz);
            printf("[CourseWindow F%d] car=(%.2f,%.2f,%.2f) "
                   "step5=(%.2f,%.2f,%.2f) length=%.2f first=%d span=%d\n",
                   frame_log, x, y, z, dx, dy, dz, step, first, span);
            prev_x = x; prev_y = y; prev_z = z; prev_valid = true;
            const int32_t indices[3] = {first, first + 1, first + span - 1};
            for (int k = 0; k < 3; ++k) {
                const int32_t idx = indices[k];
                if (idx < 0 || idx >= 256 || (k > 0 && idx == indices[k-1])) continue;
                const uint32_t entry = E9_BIND_A99EC7E60BBC3CA35846 + (uint32_t)idx * 44u;
                printf("[CourseEntry F%d n=%d idx=%d] raw0=%08X raw4=%08X "
                       "f8=%.2f f12=%.2f f16=%.2f f20=%.2f f24=%.2f "
                       "f28=%.2f raw32=%08X raw36=%08X raw40=%08X\n",
                       frame_log, k, idx,
                       (uint32_t)MEM_W(0, entry), (uint32_t)MEM_W(4, entry),
                       course_float(entry + 8u), course_float(entry + 12u),
                       course_float(entry + 16u), course_float(entry + 20u),
                       course_float(entry + 24u), course_float(entry + 28u),
                       (uint32_t)MEM_W(32, entry), (uint32_t)MEM_W(36, entry),
                       (uint32_t)MEM_W(40, entry));
            }
            fflush(stdout);
        }
    }

    if (dl_end > dl_start && (dl_end - dl_start) < 0x40000u) {
        if (frame_log <= 3 || cb_changed) {
            uint32_t pc_dbg = dl_start & 0x007FFFFFu;
            uint32_t end_dbg = dl_end & 0x007FFFFFu;
            int op_counts[256] = {0};
            printf("  [DL Dump Frame %d] First 20 cmds in 0x%08X..0x%08X:\n", frame_log, dl_start, dl_end);
            int idx_c = 0;
            for (uint32_t p = pc_dbg; p < end_dbg; p += 8, ++idx_c) {
                uint32_t w0 = (uint32_t)MEM_W(0, E9_BIND_AE056E11E2EC996FFA95 | p);
                uint32_t w1 = (uint32_t)MEM_W(4, E9_BIND_AE056E11E2EC996FFA95 | p);
                op_counts[(w0 >> 24) & 0xFF]++;
                if ((frame_log == 1 && idx_c >= 20 && idx_c < 65) || (frame_log == 2 && idx_c >= 20 && idx_c < 45)) {
                    printf("    [%02d] 0x%08X: %08X %08X (op=0x%02X)\n", idx_c, E9_BIND_AE056E11E2EC996FFA95 | p, w0, w1, (w0 >> 24) & 0xFF);
                }
            }
            printf("  [DL Opcode Summary Frame %d]:", frame_log);
            for (int op_i = 0; op_i < 256; ++op_i) {
                if (op_counts[op_i] > 0) printf(" 0x%02X:%d", op_i, op_counts[op_i]);
            }
            printf("\n");
            fflush(stdout);
        }
        g_audit_frame = frame_log;
        if (g_audit_frame == 900) {
            g_aud_tris = g_aud_w_clip = g_aud_gb_clip = g_aud_back_cull = g_aud_front_cull = 0;
        }
        if (g_road_emit_enabled) {
            g_road_emit[0] = RoadEmitSummary{};
            g_road_emit[1] = RoadEmitSummary{};
        }
        // Independent, low-volume full-track audit: sample all track materials
        // from course index 24 to 28. No drawing or game logic is changed.
        g_bridge_scene_active = false;
        if (g_bridge_scene_audit_enabled &&
            (uint32_t)MEM_W(0, E9_BIND_0750E8B5778C2F168064) == 2u && frame_log % 15 == 0) {
            const int scene_route = (int)MEM_W(0, E9_BIND_2904153E1039A78593AB);
            if (scene_route >= 24 && scene_route <= 28) {
                g_bridge_scene_active = true;
                g_bridge_scene_mat_used = g_bridge_scene_dl_used = 0;
                g_bridge_scene_mat_overflow = g_bridge_scene_dl_overflow = 0;
                g_bridge_scene_track_tri_total = g_bridge_scene_track_dl_total = 0;
                g_bridge_root_count = 0;
                g_bridge_root_current = -1;
                g_bridge_root_overflow = 0;
                printf("[BridgeSceneFrame F%d] route=%d DL=0x%08X..0x%08X\n",
                       frame_log, scene_route, dl_start, dl_end);
            }
        }
        g_bridge_source_active = false;
        if (g_bridge_source_enabled && g_bridge_scene_active) {
            auto bridge_source_read_float = [&](uint32_t addr) -> float {
                uint32_t bits = (uint32_t)MEM_W(0, addr);
                float val = 0.0f;
                std::memcpy(&val, &bits, sizeof(val));
                return val;
            };
            const float x = bridge_source_read_float(E9_BIND_62D5E763F139B510B369);
            const float y = bridge_source_read_float(E9_BIND_87234172386DDCB56DAC);
            const float z = bridge_source_read_float(E9_BIND_390BB83F4A5A83A23F0C);
            const int route = (int)MEM_W(0, E9_BIND_2904153E1039A78593AB);
            const bool stable_y = std::isfinite(y) && y > -1150.0f && y < -650.0f;
            const int stage = (route == 25 && x <= -85500.0f && x >= -90000.0f && stable_y) ? 0 :
                              ((route == 26 || route == 27) && x <= -91000.0f && x >= -97000.0f &&
                               z < -59000.0f && z > -67000.0f && stable_y) ? 1 : -1;
            if (stage >= 0 && !g_bridge_source_done[stage]) {
                g_bridge_source_done[stage] = true;
                g_bridge_source_active = true;
                g_bridge_source_stage = stage;
                g_bridge_source_tri_count = g_bridge_source_tri_printed = 0;
                g_bridge_source_last_mtx_pc = g_bridge_source_last_mtx_addr = 0;
                for (int i = 0; i < 32; ++i) {
                    g_bridge_source_vertex_addr[i] = 0;
                    g_bridge_source_vertex_mtx_pc[i] = 0;
                }
                printf("[BridgeSourceBegin S%d F%d] car=(%.2f,%.2f,%.2f) route=%d "
                       "DL=%08X..%08X segments=(%06X,%06X,%06X,%06X)\n",
                       stage,frame_log,x,y,z,route,dl_start,dl_end,
                       g_rsp_segments[0],g_rsp_segments[1],g_rsp_segments[2],g_rsp_segments[3]);
                // Dynamic top-level calls as emitted by the recompiled game.
                // This is a read-only scan of existing RAM command words.
                const uint32_t begin = dl_start & 0x007FFFFFu;
                const uint32_t end = dl_end & 0x007FFFFFu;
                unsigned calls = 0;
                if (end > begin && end - begin < 0x00040000u) {
                    for (uint32_t p = begin; p + 8 <= end; p += 8) {
                        const uint32_t dw0 = (uint32_t)MEM_W(0, E9_BIND_AE056E11E2EC996FFA95 | p);
                        if ((dw0 >> 24) != 0x06u) continue;
                        const uint32_t dw1 = (uint32_t)MEM_W(4, E9_BIND_AE056E11E2EC996FFA95 | p);
                        ++calls;
                        if (calls <= 400)
                            printf("[BridgeSourceDL S%d #%u] caller=%06X target=%06X raw=%08X flag=%02X\n",
                                   stage,calls,p,resolve_rsp_addr(dw1),dw1,(dw0 >> 16) & 0xFF);
                    }
                }
                printf("[BridgeSourceDLCount S%d] calls=%u\n",stage,calls);
                if (g_bridge_ram_dump_enabled) {
                    char filename[48];
                    std::snprintf(filename, sizeof(filename), "bridge_ram_S%d.bin", stage);
                    FILE* frame_file = std::fopen(filename, "wb");
                    if (frame_file != nullptr) {
                        // 8 MiB is the physical memory range used by this renderer.
                        // The file contains the exact *host-swapped* RDRAM bytes,
                        // so offline readers must use the same MEM_* interpretation.
                        const size_t bytes = std::fwrite(rdram, 1, 0x00800000u, frame_file);
                        const int close_result = std::fclose(frame_file);
                        if (bytes == 0x00800000u && close_result == 0) {
                            printf("[BridgeRamDump S%d] file=%s bytes=%zu "
                                   "DL=%08X..%08X\n",
                                   stage, filename, bytes, dl_start, dl_end);
                            printf("[BridgeRamSegments S%d]", stage);
                            for (int i = 0; i < 16; ++i)
                                printf(" %d:%06X", i, g_rsp_segments[i]);
                            printf("\n");
                        } else {
                            printf("[BridgeRamDumpError S%d] file=%s "
                                   "bytes=%zu close=%d\n",
                                   stage, filename, bytes, close_result);
                        }
                    } else {
                        printf("[BridgeRamDumpError S%d] cannot-open=%s\n", stage, filename);
                    }
                    fflush(stdout);
                }
            }
        }
        // Capture a sparse set of frames by world location/route, not by a
        // fixed race timestamp. Traffic and steering change arrival times.
        g_bridge_render_sample = false;
        if (g_bridge_render_trace_enabled &&
            (uint32_t)MEM_W(0, E9_BIND_0750E8B5778C2F168064) == 2u && frame_log % 15 == 0) {
            auto read_float = [&](uint32_t a) {
                uint32_t bits = (uint32_t)MEM_W(0, a);
                float v = 0.0f;
                std::memcpy(&v, &bits, sizeof(v));
                return v;
            };
            const float car_x = read_float(E9_BIND_62D5E763F139B510B369);
            const float car_y = read_float(E9_BIND_87234172386DDCB56DAC);
            const float car_z = read_float(E9_BIND_390BB83F4A5A83A23F0C);
            const int route = (int)MEM_W(0, E9_BIND_2904153E1039A78593AB);
            const bool near_bridge = std::isfinite(car_x) && std::isfinite(car_z) &&
                ((route >= 23 && route <= 29) ||
                 (car_x >= -100000.0f && car_x <= -80000.0f &&
                  car_z >= -69000.0f && car_z <= -48000.0f));
            if (near_bridge) {
                g_bridge_render_sample = true;
                g_bridge_render_mtx_count = g_bridge_render_vtx_count = 0;
                g_bridge_render_tri_count[0] = g_bridge_render_tri_count[1] = 0;
                g_bridge_render_tri_clip[0] = g_bridge_render_tri_clip[1] = 0;
                for (int k = 0; k < 2; ++k) {
                    g_bridge_render_fast[k] = 0;
                    g_bridge_render_clip_rejected[k] = 0;
                    g_bridge_render_clip_kept[k] = 0;
                    g_bridge_render_screen_tri[k] = 0;
                }
                g_bridge_last_matrix_pc = 0;
                for (int vi=0; vi<32; ++vi) {
                    g_bridge_vtx_matrix_pc[vi] = 0;
                    g_bridge_vtx_source_pc[vi] = 0;
                    g_bridge_vtx_source_addr[vi] = 0;
                }
                printf("[BridgeRenderFrame F%d] car=(%.2f,%.2f,%.2f) route=%d "
                       "DL=0x%08X..0x%08X\n", frame_log,
                       car_x,car_y,car_z,route,dl_start,dl_end);
            }
        }
        const auto y3_d0=Y3Clock::now();const double y3_c0=y3_cpu();
        execute_fast3d_dl(rdram, dl_start, 0);
        const double y3_c1=y3_cpu();y3_draw=y3_ms(y3_d0,Y3Clock::now());
        if(y3_c0>=0 && y3_c1>=y3_c0)y3_draw_cpu=y3_c1-y3_c0;
        if (g_bridge_source_active) {
            printf("[BridgeSourceEnd S%d F%d] submittedTris=%u capturedTris=%u "
                   "(includes all command addresses; diagnostic-only)\n",
                   g_bridge_source_stage,frame_log,
                   g_bridge_source_tri_count,g_bridge_source_tri_printed);
            fflush(stdout);
            g_bridge_source_active = false;
        }
        if (g_bridge_scene_active) {
            printf("[BridgeSceneSummary F%d] trackTris=%u materials=%d overflow=%u "
                   "trackDLCalls=%u uniqueDL=%d dlOverflow=%u\n",
                   frame_log, g_bridge_scene_track_tri_total,
                   g_bridge_scene_mat_used, g_bridge_scene_mat_overflow,
                   g_bridge_scene_track_dl_total, g_bridge_scene_dl_used,
                   g_bridge_scene_dl_overflow);
            // Rank by actual triangle submissions, regardless of texture ID.
            int order[k_bridge_scene_material_cap];
            for (int i = 0; i < g_bridge_scene_mat_used; ++i) order[i] = i;
            std::sort(order, order + g_bridge_scene_mat_used, [](int a, int b) {
                return g_bridge_scene_mats[a].submitted > g_bridge_scene_mats[b].submitted;
            });
            for (int k = 0; k < g_bridge_scene_mat_used; ++k) {
                const BridgeSceneMaterial& m = g_bridge_scene_mats[order[k]];
                if (k >= 18 && m.texture != 0x002928E0u && m.texture != 0x00239330u)
                    continue;
                printf("[BridgeSceneMaterial F%d] tex=0x%06X submit=%u "
                       "wBehind=%u wMixed=%u wFront=%u rasterReady=%u "
                       "hits130,140,150,160,170,120x140,200x140=(%u,%u,%u,%u,%u,%u,%u) "
                       "cmdFirst=0x%06X cmdLast=0x%06X\n",
                       frame_log, m.texture, m.submitted,
                       m.all_behind, m.mixed_w, m.all_front, m.raster_ready,
                       m.point_covered[0],m.point_covered[1],m.point_covered[2],
                       m.point_covered[3],m.point_covered[4],m.point_covered[5],
                       m.point_covered[6],m.first_pc,m.last_pc);
            }
            printf("[BridgeRootSummary F%d] rootCalls=%d overflow=%u "
                   "(source counts; not display-list execution errors)\n",
                   frame_log, g_bridge_root_count, g_bridge_root_overflow);
            for (int i = 0; i < g_bridge_root_count; ++i) {
                const BridgeRootInstance& r = g_bridge_roots[i];
                // Output track-root instances with source geometry, plus any
                // road/structure calls. Empty roots add no diagnostic value.
                if (!r.total && !r.road && !r.structure) continue;
                printf("[BridgeRoot F%d #%d] from=0x%06X target=0x%06X "
                       "tris=%u road=%u (behind=%u mixed=%u front=%u) "
                       "structure=%u other=%u raster=(%u,%u,%u) "
                       "hits140=(road=%u all=%u) firstRoadPC=0x%06X "
                       "firstRoadScreen=(%.1f,%.1f,w=%.2f) "
                       "mvp3=(%.2f,%.2f,%.2f,%.2f)\n",
                       frame_log,i,r.caller,r.target,r.total,r.road,
                       r.roadBehind,r.roadMixed,r.roadFront,
                       r.structure,r.other,r.rasterRoad,r.rasterStructure,
                       r.rasterOther,r.coverRoad140,r.coverAny140,
                       r.firstRoadTriPC,r.firstRoadX,r.firstRoadY,r.firstRoadW,
                       r.mvpRow3[0],r.mvpRow3[1],r.mvpRow3[2],r.mvpRow3[3]);
            }
            // List only a limited set of display-list entrypoints per frame.
            for (int i = 0; i < g_bridge_scene_dl_used && i < 16; ++i) {
                const BridgeSceneDL& d = g_bridge_scene_dls[i];
                printf("[BridgeSceneDL F%d] from=0x%06X target=0x%06X "
                       "depth=%d calls=%u\n",
                       frame_log, d.caller_pc, d.target_pc, d.depth, d.calls);
            }
            fflush(stdout);
            g_bridge_scene_active = false;
        }
        if (g_bridge_render_sample) {
            printf("[BridgeRenderSummary F%d] matrices=%u vertexLoads=%u "
                   "roadTris=%u roadNeedsClip=%u structureTris=%u structureNeedsClip=%u\n",
                   frame_log, g_bridge_render_mtx_count,g_bridge_render_vtx_count,
                   g_bridge_render_tri_count[0],g_bridge_render_tri_clip[0],
                   g_bridge_render_tri_count[1],g_bridge_render_tri_clip[1]);
            printf("[BridgeRenderClip F%d] "
                   "roadFast=%u roadClippedKept=%u roadClippedOut=%u roadRasterReady=%u "
                   "structureFast=%u structureClippedKept=%u structureClippedOut=%u structureRasterReady=%u\n",
                   frame_log,
                   g_bridge_render_fast[0],g_bridge_render_clip_kept[0],
                   g_bridge_render_clip_rejected[0],g_bridge_render_screen_tri[0],
                   g_bridge_render_fast[1],g_bridge_render_clip_kept[1],
                   g_bridge_render_clip_rejected[1],g_bridge_render_screen_tri[1]);
            fflush(stdout);
            g_bridge_render_sample = false;
        }
        if (g_road_emit_enabled && g_cur_seg == 2 && frame_log % 15 == 0) {
            for (int i = 0; i < 2; ++i) {
                const RoadEmitSummary& a = g_road_emit[i];
                printf("[RoadEmit F%d tex=0x%06X] tris=%d allPositive=%d behind=%d near=%d "
                       "bbox140=(%d,%d,%d) wMin=%.2f wMax=%.2f firstPC=0x%06X lastPC=0x%06X\n",
                       frame_log, i == 0 ? 0x2928E0 : 0x239330,
                       a.triangles, a.all_w_positive, a.any_w_nonpositive,
                       a.near_w, a.bbox_left, a.bbox_center, a.bbox_right,
                       a.triangles ? a.min_w : 0.0f,
                       a.triangles ? a.max_w : 0.0f, a.first_pc, a.last_pc);
            }
            fflush(stdout);
        }
        if (g_audit_frame == 900) {
            printf("[RaceAudit Frame 900] total_tris=%d w_lt_1=%d gb_clip=%d back_cull=%d front_cull=%d geom=0x%08X other_l=0x%08X\n",
                   g_aud_tris, g_aud_w_clip, g_aud_gb_clip, g_aud_back_cull, g_aud_front_cull, g_geometry_mode, g_othermode_l);
            fflush(stdout);
        }
    }

        // Feed keyboard/controller state into Cruis'n USA's controller table at 0x8014E300
    MEM_W(0, E9_BIND_79A35BAE022CF5728AC8) = 1;
    // Storage-device count is owned by the storage initializer.
    uint32_t out_buttons = g_current_buttons;
    if (g_inject_secret_car_combo.load(std::memory_order_relaxed) && (out_buttons & CONT_B) == 0u) {
        out_buttons = (out_buttons & ~0x003Fu) | 0x000Eu;
    }
    MEM_W(0, E9_BIND_B63C6ACC9A4BD5F58586) = (int32_t)out_buttons;
    MEM_W(0, E9_BIND_82656DED882BFD7F9C58) = (int32_t)g_analog_x;
    MEM_W(0, E9_BIND_1DD04E183724579B63B5) = (int32_t)g_analog_y;
    MEM_W(0, E9_BIND_90156AF07194966C1217) = 1;
    if(z7c2b::capture.active){
        uint16_t z7c2b_image[320*240];
        const uint8_t* z7c2b_raw=&rdram[fb_addr & 0x00FFFFFFu];
        for(unsigned i=0;i<320*240;++i) std::memcpy(&z7c2b_image[i],z7c2b_raw+((i*2)^2),2);
        z7c2b::capture.finish(rdram,z7c2b_image,g_cimg_addr);
    }
    hle_osViSwapBuffer(rdram, fb_addr);
    z7c2c_last.publish(fb_addr,cur_state_cb,(uint32_t)MEM_W(0,E9_BIND_0750E8B5778C2F168064),(uint32_t)frame_log,
        (uint32_t)MEM_W(0,E9_BIND_FE4C9583AF0ABC4BB124),(uint32_t)MEM_W(4,E9_BIND_FE4C9583AF0ABC4BB124),(uint32_t)MEM_W(8,E9_BIND_FE4C9583AF0ABC4BB124));

    fb_idx = (fb_idx + 1) % 3;

    for (int i = 0; i < 3; ++i) {
        MEM_W(0x20, E9_BIND_C3A2CE79B7FA537F488A + i * 0x30u) = 1;
        MEM_W(0x24, E9_BIND_C3A2CE79B7FA537F488A + i * 0x30u) = MEM_W(i * 4, E9_BIND_14E9F7F533901751D050);
    }
    MEM_W(0, E9_BIND_9D146AC4230AECE90E05) = 3;
    MEM_W(0, E9_BIND_F554182867A2C2F77538) = -1;
    MEM_W(0, E9_BIND_5832FE8E4F8579F112DB) = -1;
    MEM_W(0, E9_BIND_0E148234CB06367B9B32) = -1;
    MEM_W(0, E9_BIND_D3C3AC613AA441A0BCE0) = -1;
    MEM_W(0, E9_BIND_4E6E4115DFF9AB371ADF) = -1;
    MEM_W(0, E9_BIND_C710913027D807066910) = -1;
    MEM_W(0, E9_BIND_ED79A4613C972538363B) = 0;

    // Complete-frame fence for scenery-cache retirement.
    // The software renderer has finished rasterizing synchronously above;
    // the game's recycler can now safely reclaim records from prior frames.
    // Preserve the already-tested frame counter ordering.
    static const bool bridge_frame_fence_trace =
        std::getenv("CRUISN_BRIDGE_FRAME_FENCE_TRACE") != nullptr;
    const uint32_t submitted = (uint32_t)MEM_W(0, E9_BIND_EE3BA1DF1D12084C3CA1);
    const uint32_t retired_before = (uint32_t)MEM_W(0, E9_BIND_99E4CF83097320247C92);
    if (retired_before < submitted) {
        MEM_W(0, E9_BIND_99E4CF83097320247C92) = (int32_t)submitted;
    }
    const uint32_t retired_after = (uint32_t)MEM_W(0, E9_BIND_99E4CF83097320247C92);
    if (bridge_frame_fence_trace &&
        (frame_log == 1 || frame_log % 120 == 0 ||
         (frame_log > 1700 && frame_log < 2050 && frame_log % 15 == 0))) {
        printf("[BridgeFrameFence F%d] submitted=%u retiredBefore=%u "
               "retiredAfter=%u free=%u pending=%u mode=%s\n",
               frame_log, submitted, retired_before, retired_after,
               (unsigned)(uint32_t)MEM_W(4, E9_BIND_887CEC5F5E11277806CE),
               (unsigned)(uint32_t)MEM_W(4, E9_BIND_064606794D25616D240B),
               "permanent");
        fflush(stdout);
    }
    MEM_W(0, E9_BIND_EE3BA1DF1D12084C3CA1) = (int32_t)(submitted + 1);
    // CRUISN_AUDIO_STAGE8_FIBER_V1: run worker fibers only when opted in.
    const auto y3_a0=Y3Clock::now();const double y3_a_cpu0=y3_cpu();
    if (stage92b_armed()) {
        stage92b_pump(rdram,ctx);
    } else {
        audio8_tick(rdram);
        audio9_pump_vi(rdram, g_timer_vi_ticks.load(std::memory_order_relaxed));
    }

    
    
    const double y3_a_cpu1=y3_cpu();const auto y3_s0=Y3Clock::now();
    const bool y4_active=(cur_state_cb==E9_BIND_AC6DF3689325A1898E07 &&
        (uint32_t)MEM_W(0,E9_BIND_0750E8B5778C2F168064)==2u);
    racing17.store(y4_active);

    // High-precision steady-clock pacing: locks race simulation to rock-solid 30.00 Hz
    // (and menus to 60.00 Hz) so gameplay speed & audio stay 100% authentic at any resolution.
    static thread_local Y3Clock::time_point s_pace_deadline{};
    static thread_local bool s_pace_init = false;
    const auto target_period = std::chrono::microseconds(y4_active ? 33333 : 16667);
    if (!s_pace_init || (y3_s0 - s_pace_deadline) > std::chrono::milliseconds(80)) {
        s_pace_deadline = y3_enter + target_period;
        s_pace_init = true;
    } else {
        s_pace_deadline += target_period;
    }
    while (g_running && !qol::g_menu_open.load(std::memory_order_acquire)) {
        auto now_p = Y3Clock::now();
        if (now_p >= s_pace_deadline) break;
        auto rem_us = std::chrono::duration_cast<std::chrono::microseconds>(s_pace_deadline - now_p).count();
        if (rem_us > 2500) SDL_Delay(1);
        else std::this_thread::yield();
    }
    if (y4_active) {
        ++y4_paced;
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(y3_s0 - y3_enter).count();
        y4_requested += y4_delay_us(elapsed);
    }
    const auto y3_end=Y3Clock::now();
    ++y3_n;y3_ds+=y3_draw;y3_as+=y3_ms(y3_a0,y3_s0);
    if(y3_draw_cpu>=0){y3_dc+=y3_draw_cpu;++y3_dc_n;}
    if(y3_a_cpu0>=0 && y3_a_cpu1>=y3_a_cpu0){y3_ac+=y3_a_cpu1-y3_a_cpu0;++y3_ac_n;}
    y3_ss+=y3_ms(y3_s0,y3_end);y3_ts+=y3_ms(y3_enter,y3_end);
    y3_tris+=y3_tri;y3_rects+=y3_rect;
    if(y3_n==30){
        const unsigned y3_seg=(unsigned)(uint32_t)MEM_W(0,E9_BIND_0750E8B5778C2F168064);
        const int y3_route=y3_seg==2?(int)MEM_W(0,E9_BIND_2904153E1039A78593AB):-1;
        printf("[Stage99YA4 Profile] frame=%d seg=%u state=%08x route=%d n=%u interval_ms=%.3f submit_ms=%.3f dl_wall_ms=%.3f dl_cpu_ms=%.3f audio_wall_ms=%.3f audio_cpu_ms=%.3f sleep_ms=%.3f tri_calls=%.1f rect_calls=%.1f paced_frames=%u requested_sleep_ms=%.3f\n",
            frame_log,y3_seg,cur_state_cb,y3_route,y3_n,y3_gap_n?y3_gap/y3_gap_n:0.,y3_ts/y3_n,y3_ds/y3_n,y3_dc_n?y3_dc/y3_dc_n:-1.,y3_as/y3_n,y3_ac_n?y3_ac/y3_ac_n:-1.,y3_ss/y3_n,double(y3_tris)/y3_n,double(y3_rects)/y3_n,y4_paced,double(y4_requested)/y3_n);
        fflush(stdout);
        y3_n=y3_gap_n=y3_dc_n=y3_ac_n=0;y3_gap=y3_ds=y3_dc=y3_as=y3_ac=y3_ss=y3_ts=0.;y3_tris=y3_rects=0;y4_paced=y4_requested=0;
    }
}

extern "C" void hle_load_segment(uint8_t* rdram, int32_t seg_idx) {
    struct SegEntry { uint32_t rom_s, rom_e, vram_s, vram_e, bss_s, bss_e; };
    static const SegEntry seg_table[4] = {
        { 0x0003D860, 0x0003E6F0, E9_BIND_5EA1E5E5C76BAB59A3DB, E9_BIND_46EDD3671C09E9D3BEE6, E9_BIND_E81857197EF1534DEA1D, E9_BIND_46EDD3671C09E9D3BEE6 },
        { 0x0007F110, 0x00080480, E9_BIND_8B1C9D3398974A061089, E9_BIND_E3F75FF88418FE60C4D8, E9_BIND_F10C54A1BABE64E898C1, E9_BIND_E3F75FF88418FE60C4D8 },
        { 0x0003E6F0, 0x0005EA10, E9_BIND_5EA1E5E5C76BAB59A3DB, E9_BIND_7F9801705364A180C436, E9_BIND_8650842802715670DA40, E9_BIND_7F9801705364A180C436 },
        { 0x0005EA10, 0x0007F110, E9_BIND_5EA1E5E5C76BAB59A3DB, E9_BIND_ED7E092BADB48B30F638, E9_BIND_A04E6BCD551338F53D4A, E9_BIND_ED7E092BADB48B30F638 },
    };
    static bool seg1_loaded = false;
    if (seg_idx >= 0 && seg_idx < 4) {
        const auto& s = seg_table[seg_idx];
        if (seg_idx == 1 && seg1_loaded) {
            // Do not wipe Segment 1 .bss (0x800017F0..0x8000AA50) after func_800007C4 initializes it!
            copy_rom_to_rdram_swapped(rdram, s.rom_s, s.rom_e, s.vram_s, 0, 0);
        } else {
            copy_rom_to_rdram_swapped(rdram, s.rom_s, s.rom_e, s.vram_s, s.bss_s, s.bss_e);
            if (seg_idx == 1) seg1_loaded = true;
        }
    }
}

static uint32_t g_pending_thread_id = 0;
static uint32_t g_pending_thread_entry = 0;
static uint32_t g_pending_thread_arg = 0;
static uint32_t g_pending_thread_stack = 0;

extern "C" void hle_osCreateThread(uint8_t* rdram, recomp_context* ctx) {
    g_pending_thread_id    = (uint32_t)ctx->r5;
    g_pending_thread_entry = (uint32_t)ctx->r6;
    g_pending_thread_arg   = (uint32_t)ctx->r7;
    // CRUISN_AUDIO_STAGE8_FIBER_V1: capture the fifth ABI argument (N64 stack pointer).
    g_pending_thread_stack = (uint32_t)MEM_W(16, ctx->r29);
    printf("[OS] osCreateThread(id=%u, entry=0x%08X, arg=0x%08X)\n",
           g_pending_thread_id, g_pending_thread_entry, g_pending_thread_arg);
    fflush(stdout);
}

extern "C" void hle_osStartThread(uint8_t* rdram, recomp_context* ctx) {
    uint32_t id    = g_pending_thread_id;
    uint32_t entry = g_pending_thread_entry;
    uint32_t arg   = g_pending_thread_arg;
    g_pending_thread_entry = 0;
    if (entry == E9_BIND_E71CB75A85632BAA4C66 || entry == E9_BIND_B0EADD28BF03A2273BD7) {
        printf("[OS] osStartThread -> Launching thread %u at 0x%08X\n", id, entry);
        fflush(stdout);
        ctx->r4 = (int32_t)arg;
        recomp_func_t* fn = get_function((int32_t)entry);
        if (fn) fn(rdram, ctx);
    } else if (entry != 0) {
        printf("[OS] osStartThread -> Registered background thread %u at 0x%08X (non-blocking)\n", id, entry);
        audio8_note_start(id, entry, arg, g_pending_thread_stack);
        fflush(stdout);
    }
}


int emulation_thread_func(void* data) {
    auto* rdram_ptr = reinterpret_cast<uint8_t*>(data);
    recomp_context ctx = {0};
    ctx.f_odd = &ctx.f0.u32h;

    printf("[EmuThread] Pre-loading N64 boot and segment 0...\n");
    memset(rdram_ptr, 0, 0x00800000);
    *(int32_t*)&rdram_ptr[0x00000300] = 1;
    copy_rom_to_rdram_swapped(rdram_ptr, 0x00001000, 0x0003D860, E9_BIND_A7A9CBA83290A2D86334, E9_BIND_B1337B7301ECEBA63819, E9_BIND_75763FF51D0A265E6009);
    hle_load_segment(rdram_ptr, 0);

    ctx.r29 = (int32_t)E9_BIND_CA778A9DFE97E6C8BCC3;
    printf("[EmuThread] Invoking recomp_entrypoint (0x80100000)...\n");
    fflush(stdout);
    recomp_entrypoint(rdram_ptr, &ctx);
    return 0;
}

bool cruisn_read_verified_rom(uint32_t off, void* dst, size_t len) {
    if (!dst || off > g_rom_be.size() || len > g_rom_be.size() - off) return false;
    std::memcpy(dst, g_rom_be.data() + off, len);
    return true;
}

size_t cruisn_verified_rom_size() {
    return g_rom_be.size();
}

static int release_startup_error(const char* operation,const char* detail){
    std::string message=std::string(operation)+": "+(detail?detail:"unknown error");
    std::fprintf(stderr,"%s\n",message.c_str());std::fflush(stderr);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Cruis'n USA - startup error",message.c_str(),nullptr);
    return 1;
}
int main(int argc, char** argv) {
    SDL_SetMainReady();
    try {
        const bool diagnostic=argc==2 && std::strcmp(argv[1],"--diagnostics")==0;
        z6::require(argc==1||diagnostic,"Launch without arguments, or use --diagnostics.");
        char* base=SDL_GetBasePath(); z6::require(base!=nullptr,"Cannot locate executable folder");
        auto folder=std::filesystem::u8path(base); SDL_free(base);
        std::filesystem::current_path(folder);
        cusa100release::configure(diagnostic); diagnostics19=diagnostic;
        g_rom_be=z6::load_rom(); // verify actual bytes BEFORE creating any saves or locks
        z6::prepare(); z6::finish_verified_profile();
        std::puts("STAGE100B4_NATIVE_STARTUP_PASS");std::fflush(stdout);
    } catch(const std::exception& e){std::fprintf(stderr,"[Stage100B4 Refuse] %s\n",e.what());SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Cruis'n USA - startup error",e.what(),nullptr);return 1;}
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");
    signal(SIGINT, sigint_handler);
    // Standalone uses SDL input only; never change the launching terminal.

    qol::load_settings(qol::g_settings);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK | SDL_INIT_TIMER) < 0) {
        return release_startup_error("SDL_Init",SDL_GetError());
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    int init_w = (qol::g_settings.aspect_mode == qol::ASPECT_16_9) ? 1280 : 960;
    int init_h = 720;
    const bool menu_shot_mode = (std::getenv("CW_MENU_SHOT") != nullptr);
    const bool jb_autotest_env = (std::getenv("CW_JUKEBOX_AUTOTEST") != nullptr);
    if (const char* ew = std::getenv("CW_WIN_W")) init_w = std::clamp(std::atoi(ew), 320, 3840);
    if (const char* eh = std::getenv("CW_WIN_H")) init_h = std::clamp(std::atoi(eh), 240, 2160);
    Uint32 win_flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI;
    if (menu_shot_mode || jb_autotest_env) {
        win_flags |= SDL_WINDOW_HIDDEN;
    } else {
        win_flags |= SDL_WINDOW_SHOWN;
        if (qol::g_settings.fullscreen) win_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    SDL_Window* window = SDL_CreateWindow("Cruis'n USA Recomp v1.1.1",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, init_w, init_h, win_flags);
    if(!window)return release_startup_error("SDL_CreateWindow",SDL_GetError());
    {
        SDL_Surface* icon_surf = SDL_CreateRGBSurfaceFrom(
            const_cast<uint32_t*>(cruisn_icon::kPixelsRGBA),
            cruisn_icon::kWidth, cruisn_icon::kHeight, 32, cruisn_icon::kWidth * 4,
            0x000000FFu, 0x0000FF00u, 0x00FF0000u, 0xFF000000u);
        if (icon_surf) {
            SDL_SetWindowIcon(window, icon_surf);
            SDL_FreeSurface(icon_surf);
        }
    }

    SDL_GLContext gl_ctx = SDL_GL_CreateContext(window);
    if (!gl_ctx) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
        gl_ctx = SDL_GL_CreateContext(window);
    }
    if (!gl_ctx) return release_startup_error("SDL_GL_CreateContext", SDL_GetError());
    SDL_GL_SetSwapInterval(1);

    glr::Renderer gl_renderer;
    if (!gl_renderer.init()) {
        return release_startup_error("GLRenderer", "Failed to initialize OpenGL 3.3 renderer");
    }

    SDL_GameController* controller = nullptr;
    SDL_Joystick* joystick = nullptr;
    auto open_best_pad = [&]() {
        if (controller && !SDL_GameControllerGetAttached(controller)) {
            SDL_GameControllerClose(controller);
            controller = nullptr;
        }
        if (joystick && !SDL_JoystickGetAttached(joystick)) {
            SDL_JoystickClose(joystick);
            joystick = nullptr;
        }
        if (!controller) {
            for (int i = 0; i < SDL_NumJoysticks(); ++i) {
                if (SDL_IsGameController(i)) {
                    controller = SDL_GameControllerOpen(i);
                    if (controller) break;
                }
            }
        }
        if (!controller && !joystick) {
            for (int i = 0; i < SDL_NumJoysticks(); ++i) {
                if (!SDL_IsGameController(i)) {
                    joystick = SDL_JoystickOpen(i);
                    if (joystick) break;
                }
            }
        }
    };
    open_best_pad();

    std::vector<uint8_t> rdram;
    try{rdram.resize(0x40000000ULL,0);}catch(const std::exception& e){return release_startup_error("Guest memory",e.what());}
    g_rdram = &rdram;

    // ROM already loaded and verified before initializing video or memory.

    // CRUISN_AUDIO_STAGE19_TRACE_V1: announce trace mode; no scheduling/audio modifications.
    if (const char* audio19=std::getenv("CRUISN_AUDIO_STAGE19")) {
        if (std::strcmp(audio19,"trace")==0) {
            std::printf("[AudioStage19] TRACE-ONLY enabled; original N64 sound paths are not restored\n");
            std::fflush(stdout);
        }
    }

    // Standalone has no listening web viewer; SDL window is the display.
    SDL_TimerID vblank_timer = SDL_AddTimer(16, vblank_timer_callback, nullptr);
    if(!vblank_timer)return release_startup_error("SDL_AddTimer",SDL_GetError());
    SDL_Thread* emu_thread = SDL_CreateThreadWithStackSize(emulation_thread_func, "EmuThread", 8u*1024u*1024u, rdram.data());
    if(!emu_thread){SDL_RemoveTimer(vblank_timer);return release_startup_error("SDL_CreateThread",SDL_GetError());}

    SDL_Event event;
    uint32_t frame_count = 0;
    Stage96FPS stage96_fps;
    bool prev_menu_active = false;
    std::shared_ptr<const glr::SceneFrame> active_frame;
    uint64_t active_serial = 0;
    int interp_substep = 0;
    auto last_swap_time = std::chrono::steady_clock::now();
    double smooth_vsync_s = 1.0 / 60.0;

    while (g_running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                g_running = false;
            } else if (event.type == SDL_CONTROLLERDEVICEADDED || event.type == SDL_CONTROLLERDEVICEREMOVED ||
                       event.type == SDL_JOYDEVICEADDED || event.type == SDL_JOYDEVICEREMOVED) {
                open_best_pad();
            } else if (event.type == SDL_KEYDOWN) {
                if (!event.key.repeat && event.key.keysym.sym == SDLK_F12) {
                    int sw = 0, sh = 0;
                    SDL_GL_GetDrawableSize(window, &sw, &sh);
                    std::string p = "screenshot_" + std::to_string(frame_count) + ".bmp";
                    gl_renderer.save_window_screenshot_bmp(p, sw, sh);
                    std::printf("[Screenshot] Saved %s\n", p.c_str());
                    std::fflush(stdout);
                } else {
                    bool handled = qol::g_menu.handle_key(event.key.keysym.sym, (SDL_Keymod)event.key.keysym.mod, qol::g_settings, window);
                    if (!handled && !event.key.repeat &&
                        (event.key.keysym.sym == SDLK_TAB || event.key.keysym.sym == SDLK_LSHIFT || event.key.keysym.sym == SDLK_RSHIFT)) {
                        int hs = g_menu_hint_screen.load(std::memory_order_relaxed);
                        if (hs == 1 && qol::g_settings.unlock_secret_cars) g_secret_cars_page.store(!g_secret_cars_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
                        else if (hs == 2 && qol::g_settings.unlock_tracks) g_secret_tracks_page.store(!g_secret_tracks_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
                    }
                }
            }
        }
        if (controller && SDL_GameControllerGetAttached(controller)) {
            qol::g_menu.poll_gamepad(controller, qol::g_settings, window);
        } else if (joystick && SDL_JoystickGetAttached(joystick)) {
            qol::g_menu.poll_joystick(joystick, qol::g_settings, window);
        }
        if (qol::g_quit_requested.load(std::memory_order_acquire)) {
            g_running = false;
        }
        const bool menu_active = qol::g_menu_open.load(std::memory_order_acquire);
        if (menu_active != prev_menu_active) {
            if (!menu_active || !qol::g_jukebox.active.load(std::memory_order_acquire)) {
                stage99z4_audio_set_paused(menu_active);
            }
            prev_menu_active = menu_active;
        }

        uint16_t buttons = 0; int8_t stick_x = 0; int8_t stick_y = 0;
        const Uint8* keystate = SDL_GetKeyboardState(NULL);
        if (!menu_active && g_active_overlay_seg == 2) {
            uint16_t gas_mask   = (uint16_t)(*(int32_t*)&rdram[0x0014E360]);
            uint16_t brake_mask = (uint16_t)(*(int32_t*)&rdram[0x0014E370]);
            if (gas_mask == 0)   gas_mask   = CONT_Z;
            if (brake_mask == 0) brake_mask = 0x0030;

            if (keystate[SDL_SCANCODE_LEFT] || keystate[SDL_SCANCODE_A])  { buttons |= CONT_LEFT;  stick_x = -80; }
            if (keystate[SDL_SCANCODE_RIGHT] || keystate[SDL_SCANCODE_D]) { buttons |= CONT_RIGHT; stick_x = 80; }
            if (keystate[SDL_SCANCODE_UP] || keystate[SDL_SCANCODE_W] ||
                keystate[SDL_SCANCODE_SPACE] || keystate[SDL_SCANCODE_X]) {
                buttons |= gas_mask | CONT_Z;
                stick_y = 80;
            }
            if (keystate[SDL_SCANCODE_DOWN] || keystate[SDL_SCANCODE_S] ||
                keystate[SDL_SCANCODE_Z]) {
                buttons |= brake_mask | 0x0030;
                stick_y = -80;
            }
            if (keystate[SDL_SCANCODE_C] || keystate[SDL_SCANCODE_V])   buttons |= CONT_A;   // Camera view (original A)
            if (keystate[SDL_SCANCODE_M] || keystate[SDL_SCANCODE_TAB]) buttons |= CONT_B; // Radio / Music (original B)
            if (keystate[SDL_SCANCODE_E]) buttons |= 0x0008; // C-Up (Gear Up)
            if (keystate[SDL_SCANCODE_Q]) buttons |= 0x0004; // C-Down (Gear Down)
            if (keystate[SDL_SCANCODE_H]) buttons |= 0x0001; // C-Right (display)
            if (keystate[SDL_SCANCODE_RETURN]) buttons |= CONT_START;

            static uint32_t race_dbg_tick = 0;
            if ((++race_dbg_tick % 60) == 0) {
                int32_t gas_raw   = *(int32_t*)&rdram[0x0014E3A8];
                int32_t brake_raw = *(int32_t*)&rdram[0x0014E3AC];
                float steer_f     = *(float*)&rdram[0x0014E3B0];
                float gas_f       = *(float*)&rdram[0x00046F78];
                printf("[RaceInput] btns=0x%04X gas_mask=0x%04X gas_raw=%d brake_raw=%d steer=%.2f gas_f=%.2f cur_fn=0x%08X prev_fn=0x%08X\n",
                       buttons, gas_mask, gas_raw, brake_raw, steer_f, gas_f, g_cur_seg2_fn, g_prev_seg2_fn);
                fflush(stdout);
            }
        } else if (!menu_active) {
            if (keystate[SDL_SCANCODE_LEFT] || keystate[SDL_SCANCODE_A])  { buttons |= CONT_LEFT; stick_x = -80; }
            if (keystate[SDL_SCANCODE_RIGHT] || keystate[SDL_SCANCODE_D]) { buttons |= CONT_RIGHT; stick_x = 80; }
            if (keystate[SDL_SCANCODE_UP] || keystate[SDL_SCANCODE_W])    { buttons |= CONT_UP; stick_y = 80; }
            if (keystate[SDL_SCANCODE_DOWN] || keystate[SDL_SCANCODE_S])  { buttons |= CONT_DOWN; stick_y = -80; }
            if (keystate[SDL_SCANCODE_SPACE] || keystate[SDL_SCANCODE_X]) buttons |= CONT_A;
            if (g_active_overlay_seg == 3 && keystate[SDL_SCANCODE_DELETE]) buttons |= 0x0003; // original C-Left + C-Right erase prompt
            if (keystate[SDL_SCANCODE_Z]) buttons |= CONT_B;
            if (keystate[SDL_SCANCODE_RETURN]) buttons |= CONT_START;
        }

        if (!menu_active && controller && SDL_GameControllerGetAttached(controller) && (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)) {
            cusa100pad::Input p{};
            p.lx=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTX);
            p.ly=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTY);
            if (SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_LEFT))  p.lx = -32767;
            if (SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) p.lx =  32767;
            if (SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_UP))    p.ly = -32767;
            if (SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_DOWN))  p.ly =  32767;
            p.lt=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_TRIGGERLEFT);
            p.rt=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
            p.a=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_A);
            p.x=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_X);
            p.b=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_B);
            p.y=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_Y);
            p.lb=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
            p.rb=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
            p.start=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_START);
            p.back=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_BACK);
            const bool race=g_active_overlay_seg==2;
            static bool prev_pad_secret_btn = false;
            const bool pad_secret_btn = (!race && (p.lb || p.rb));
            if (pad_secret_btn && !prev_pad_secret_btn) {
                int hs = g_menu_hint_screen.load(std::memory_order_relaxed);
                if (hs == 1 && qol::g_settings.unlock_secret_cars) g_secret_cars_page.store(!g_secret_cars_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
                else if (hs == 2 && qol::g_settings.unlock_tracks) g_secret_tracks_page.store(!g_secret_tracks_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
            }
            prev_pad_secret_btn = pad_secret_btn;
            uint16_t gas=0,brake=0;
            if(race){gas=(uint16_t)(*(int32_t*)&rdram[0x0014E360]);brake=(uint16_t)(*(int32_t*)&rdram[0x0014E370]);}
            const auto mapped=cusa100pad::map(p,race,gas,brake);
            buttons|=mapped.buttons;if(mapped.x)stick_x=mapped.x;if(mapped.y)stick_y=mapped.y;
            static unsigned last=0;
            const unsigned special=race?(unsigned(p.y)|unsigned(p.b)<<1|unsigned(p.rb)<<2|unsigned(p.lb)<<3|unsigned(p.rt>4000)<<4|unsigned(p.lt>4000)<<5|unsigned(p.back)<<6):0;
            if(special!=last){std::printf("[Stage100C3B Controller] race=%d special=%02x mapped=%04x combined=%04x\n",int(race),special,unsigned(mapped.buttons),unsigned(buttons));last=special;}
        } else if (!menu_active && joystick && SDL_JoystickGetAttached(joystick) && (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)) {
            // Generic USB Joystick / Arcade Stick / Steering Wheel fallback
            cusa100pad::Input p{};
            const int naxes = SDL_JoystickNumAxes(joystick);
            const int nbtns = SDL_JoystickNumButtons(joystick);
            auto jbtn = [&](int idx) -> bool { return idx < nbtns && SDL_JoystickGetButton(joystick, idx) != 0; };
            if (naxes > 0) p.lx = SDL_JoystickGetAxis(joystick, 0);
            if (naxes > 1) p.ly = SDL_JoystickGetAxis(joystick, 1);
            if (SDL_JoystickNumHats(joystick) > 0) {
                const uint8_t hat = SDL_JoystickGetHat(joystick, 0);
                if (hat & SDL_HAT_LEFT)  p.lx = -32767;
                if (hat & SDL_HAT_RIGHT) p.lx =  32767;
                if (hat & SDL_HAT_UP)    p.ly = -32767;
                if (hat & SDL_HAT_DOWN)  p.ly =  32767;
            }
            p.a     = jbtn(0);
            p.b     = jbtn(1);
            p.x     = jbtn(2);
            p.y     = jbtn(3);
            p.lb    = jbtn(4);
            p.rb    = jbtn(5);
            p.back  = jbtn(6) || jbtn(8);
            p.start = jbtn(7) || jbtn(9);
            const bool race = g_active_overlay_seg == 2;
            static bool prev_joy_secret_btn = false;
            const bool joy_secret_btn = (!race && (p.lb || p.rb));
            if (joy_secret_btn && !prev_joy_secret_btn) {
                int hs = g_menu_hint_screen.load(std::memory_order_relaxed);
                if (hs == 1 && qol::g_settings.unlock_secret_cars) g_secret_cars_page.store(!g_secret_cars_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
                else if (hs == 2 && qol::g_settings.unlock_tracks) g_secret_tracks_page.store(!g_secret_tracks_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
            }
            prev_joy_secret_btn = joy_secret_btn;
            uint16_t gas = 0, brake = 0;
            if (race) { gas = (uint16_t)(*(int32_t*)&rdram[0x0014E360]); brake = (uint16_t)(*(int32_t*)&rdram[0x0014E370]); }
            const auto mapped = cusa100pad::map(p, race, gas, brake);
            buttons |= mapped.buttons;
            if (mapped.x) stick_x = mapped.x;
            if (mapped.y) stick_y = mapped.y;
        }

        // Focus and freshness are required; keyboard remains available.
        stage99v::Pad xpad{};
        bool pad_ok=!menu_active && (SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)&&stage99v::read(xpad);
        static bool pad_prev=false; static unsigned pad_ticks=0; static unsigned special_prev=0;
        if(pad_ok!=pad_prev){std::printf("[Stage99V Pad] active=%d\n",(int)pad_ok);pad_prev=pad_ok;}
        if(!pad_ok)special_prev=0;
        if(pad_ok){
            const bool race=g_active_overlay_seg==2;
            static bool prev_xpad_secret_btn = false;
            const bool xpad_secret_btn = (!race && ((xpad.buttons & 0x0300u) != 0));
            if (xpad_secret_btn && !prev_xpad_secret_btn) {
                int hs = g_menu_hint_screen.load(std::memory_order_relaxed);
                if (hs == 1 && qol::g_settings.unlock_secret_cars) g_secret_cars_page.store(!g_secret_cars_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
                else if (hs == 2 && qol::g_settings.unlock_tracks) g_secret_tracks_page.store(!g_secret_tracks_page.load(std::memory_order_relaxed), std::memory_order_relaxed);
            }
            prev_xpad_secret_btn = xpad_secret_btn;
            uint16_t gas=0,brake=0;
            if(race){gas=(uint16_t)(*(int32_t*)&rdram[0x0014E360]);brake=(uint16_t)(*(int32_t*)&rdram[0x0014E370]);}
            auto g=stage99v::map(xpad,race,gas,brake);
            buttons|=g.buttons;if(g.x)stick_x=g.x;if(g.y)stick_y=g.y;
            unsigned special=xpad.buttons&0xf3a0u;
            if(special!=special_prev){std::printf("[Stage99V Button] race=%d raw=%04x changed=%04x mapped=%04x combined=%04x\n",(int)race,xpad.buttons,special^special_prev,(unsigned)g.buttons,(unsigned)buttons);std::fflush(stdout);special_prev=special;}
            if(++pad_ticks%60==0)std::printf("[Stage99V Pad] samples=%u race=%d raw_lx=%d lt=%d rt=%d mapped=%04x x=%d y=%d\n",pad_ticks,(int)race,xpad.lx,xpad.lt,xpad.rt,(unsigned)g.buttons,(int)g.x,(int)g.y);
        }
        g_current_buttons = buttons; g_analog_x = stick_x; g_analog_y = stick_y;
        if ((buttons & CONT_START) && g_active_overlay_seg == 2) {
            glr::g_bridge.pause_snap_wanted.store(true, std::memory_order_relaxed);
        }


        if (frame_count++ % 60 == 0) {
            uint32_t vi_status = *(uint32_t*)&(*g_rdram)[0x04400000];
            printf("[MainLoop] Heartbeat - N64 VI Status Register: 0x%08X\n", vi_status);
            fflush(stdout);
        }

        // Observe timer callbacks and N64 message delivery without altering behavior.
        static const bool timer_hle_trace =
            std::getenv("CRUISN_TIMER_HLE_TRACE") != nullptr;
        if (timer_hle_trace && (frame_count % 120 == 1)) {
            printf("[TimerHLE] hostLoops=%u viTicks=%llu viDeliveryAttempts=%llu "
                   "sendCalls=%llu setEventCalls=%llu recvCalls=%llu "
                   "emptyPoll=%llu fakeBlockSuccess=%llu viQueue=%s "
                   "overlay=%u gameSubmitted=%u\n",
                   frame_count,
                   (unsigned long long)g_timer_vi_ticks.load(std::memory_order_relaxed),
                   (unsigned long long)g_timer_vi_delivery_attempts.load(std::memory_order_relaxed),
                   (unsigned long long)g_timer_mesg_send_calls.load(std::memory_order_relaxed),
                   (unsigned long long)g_timer_set_event_calls.load(std::memory_order_relaxed),
                   (unsigned long long)g_timer_mesg_recv_calls.load(std::memory_order_relaxed),
                   (unsigned long long)g_timer_mesg_recv_empty_nonblock.load(std::memory_order_relaxed),
                   (unsigned long long)g_timer_mesg_recv_empty_block.load(std::memory_order_relaxed),
                   g_vi_message_queue ? "registered" : "none",
                   (unsigned)g_active_overlay_seg,
                   (unsigned)*(uint32_t*)&(*g_rdram)[0x00147698]);
            fflush(stdout);
        }

        *(uint32_t*)&(*g_rdram)[0x00147680] = 0;
        uint64_t stage96_serial = stage96_swaps.load(std::memory_order_acquire);
        bool got_new_scene = false;
        {
            std::lock_guard<std::mutex> lk(glr::g_bridge.mtx);
            if (glr::g_bridge.serial != active_serial && glr::g_bridge.published) {
                active_frame = glr::g_bridge.published;  // O(1) zero-copy pointer swap!
                active_serial = glr::g_bridge.serial;
                interp_substep = 0;
                got_new_scene = true;
            }
        }

        int win_w = 0, win_h = 0;
        SDL_GL_GetDrawableSize(window, &win_w, &win_h);
        if (win_w < 1) win_w = 640;
        if (win_h < 1) win_h = 480;

        // Smooth evenly-spaced substep interpolation (eliminates 30Hz/60Hz phase-beat judder!)
        // On 60Hz: steps=2 -> exact 0.50, 1.00, 0.50, 1.00! On 120Hz: 0.25, 0.50, 0.75, 1.00!
        int steps_per_game_frame = std::clamp(static_cast<int>(std::lround((1.0 / 30.0) / std::max(0.004, smooth_vsync_s))), 2, 6);
        float interp_t = 1.0f;
        if (active_frame && qol::g_settings.fps_mode == qol::FPS_SMOOTH_60 && !menu_active &&
            active_frame->is_racing && !active_frame->is_legacy && active_frame->interp_ready) {
            ++interp_substep;
            interp_t = std::clamp(static_cast<float>(interp_substep) / static_cast<float>(steps_per_game_frame), 0.0f, 1.0f);
        }

        bool take_pause_snap = glr::g_bridge.pause_snap_wanted.exchange(false, std::memory_order_relaxed);
        int fb_w = 0, fb_h = 0;
        if (active_frame) {
            gl_renderer.render_frame(*active_frame, interp_t, win_w, win_h, qol::g_settings, take_pause_snap, fb_w, fb_h);
        }

        gl_renderer.begin_ui();
        auto painter = gl_renderer.make_ui_painter();
        if (qol::g_settings.show_fps && !menu_active) {
            static uint32_t fps_last = 0, fps_frames = 0, fps_val = 0;
            ++fps_frames;
            uint32_t now_ms = SDL_GetTicks();
            if (now_ms - fps_last >= 500u) {
                fps_val = (fps_frames * 1000u) / std::max(1u, now_ms - fps_last);
                fps_frames = 0;
                fps_last = now_ms;
            }
            const float sc = std::clamp(std::min(win_w / 1280.0f, win_h / 720.0f), 0.7f, 4.0f);
            char badge[96];
            const char* mode_tag = (qol::g_settings.fps_mode == qol::FPS_SMOOTH_60) ? "60FPS" : "30FPS";
            std::snprintf(badge, sizeof(badge), "%u FPS  %dx%d  %s", fps_val, fb_w, fb_h, mode_tag);
            float fsz = 15.0f * sc;
            float tw = painter.measure_text(fsz, badge);
            float bw = tw + 18.0f * sc;
            float bh = fsz + 10.0f * sc;
            float bx = static_cast<float>(win_w) - bw - 14.0f * sc;
            float by = 12.0f * sc;
            painter.grad_rect(bx, by, bw, bh,
                              {48, 16, 36, 215}, {28, 12, 34, 215},
                              {14, 8, 22, 232}, {22, 10, 26, 232});
            painter.fill_rect(bx, by, bw, std::max(1.0f, 1.5f * sc), {255, 212, 86, 235});
            painter.text(bx + 9.0f * sc, by + 4.5f * sc, fsz, badge, {255, 232, 112, 255}, true);
        }
        if (!menu_active) {
            const int hs = g_menu_hint_screen.load(std::memory_order_relaxed);
            if (hs == 1 || hs == 2) {
                const float sc = std::clamp(std::min(win_w / 1280.0f, win_h / 720.0f), 0.65f, 4.0f);
                const bool active_sec = (hs == 1)
                    ? (qol::g_settings.unlock_secret_cars && g_secret_cars_page.load(std::memory_order_relaxed))
                    : (qol::g_settings.unlock_tracks && g_secret_tracks_page.load(std::memory_order_relaxed));
                const char* msg = nullptr;
                if (hs == 1) {
                    const bool upg = qol::g_settings.unlock_upgrades;
                    const bool sec = qol::g_settings.unlock_secret_cars;
                    if (sec && active_sec) {
                        msg = upg
                            ? "[SECRET: ATV / SCHOOL BUS / POLICE]   UP/DN: Speed + Paint   TAB/LB: Normal"
                            : "[SECRET VEHICLES: ATV / SCHOOL BUS / POLICE]   TAB/LB: Normal";
                    } else if (sec && upg) {
                        msg = "UP/DN: Faster Cars + Paint (LV 1-4)   |   TAB/LB: Secret Vehicles (ATV/Bus/Police)";
                    } else if (sec) {
                        msg = "TAB / LB: Switch to Secret Vehicles (ATV / School Bus / Police Car)";
                    } else {
                        msg = "UP / DOWN: Select Faster Car Upgrades & Paint Colors (LV 1-4)";
                    }
                } else {
                    msg = active_sec
                        ? "[SECRET: Golden Gate / San Fran / Indiana / Wash D.C.]   TAB/LB: Normal Tracks"
                        : "All 14 Tracks Unlocked!   TAB/LB: Secret Tracks (Golden Gate / SF / Indiana / D.C.)";
                }
                const float fsz = 14.5f * sc;
                const float tw = painter.measure_text(fsz, msg) + 26.0f * sc;
                const float th = fsz + 14.0f * sc;
                const float bx = std::max(6.0f, (static_cast<float>(win_w) - tw) * 0.5f);
                const float by = std::max(6.0f, static_cast<float>(win_h) - th - 10.0f * sc);
                qol::Color4 top_bg = active_sec ? qol::Color4{158, 28, 38, 228} : qol::Color4{32, 18, 52, 220};
                qol::Color4 bot_bg = active_sec ? qol::Color4{86, 14, 26, 238}  : qol::Color4{14, 10, 30, 236};
                painter.grad_rect(bx, by, std::min(tw, static_cast<float>(win_w) - 12.0f), th, top_bg, top_bg, bot_bg, bot_bg);
                painter.fill_rect(bx, by, std::min(tw, static_cast<float>(win_w) - 12.0f), std::max(1.0f, 1.5f * sc), {255, 214, 88, 240});
                painter.text(bx + 13.0f * sc, by + 6.5f * sc, fsz, msg, {255, 236, 118, 255}, true);
            }
        }
        qol::g_menu.render(painter, win_w, win_h, qol::g_settings, SDL_GetTicks());
        gl_renderer.flush_ui(win_w, win_h);

        static const bool jb_autotest_mode = (std::getenv("CW_JUKEBOX_AUTOTEST") != nullptr);
        static bool jb_autotest_started = false;
        static auto jb_autotest_tp = std::chrono::steady_clock::now();
        if (jb_autotest_mode && !jb_autotest_started && active_frame && stage92b_armed() && frame_count >= 90) {
            jb_autotest_started = true;
            jb_autotest_tp = std::chrono::steady_clock::now();
            qol::g_menu.page = qol::MenuState::kPageJukebox;
            qol::g_menu.jukebox_selected = 1; // Surfari Monster!
            qol::g_jukebox.active.store(true, std::memory_order_release);
            qol::g_menu_open.store(true, std::memory_order_release);
            qol::g_jukebox.request_play_album(1);
            std::fprintf(stderr, "[JukeboxTest] Opened ESC Jukebox & started Playable Album at track #02\n");
            std::fflush(stderr);
        }
        if (jb_autotest_mode && jb_autotest_started) {
            auto jb_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - jb_autotest_tp).count();
            if (jb_ms >= 8500) {
                const char* sdir = std::getenv("CW_SHOT_DIR");
                std::string shot_dir = sdir ? sdir : "/tmp/cusa_jb_shots";
                std::filesystem::create_directories(shot_dir);
                if (active_frame) {
                    int fbw2 = 0, fbh2 = 0;
                    gl_renderer.render_frame(*active_frame, 1.0f, win_w, win_h, qol::g_settings, false, fbw2, fbh2);
                    gl_renderer.begin_ui();
                    auto pt = gl_renderer.make_ui_painter();
                    qol::g_menu.render(pt, win_w, win_h, qol::g_settings, 12345u);
                    gl_renderer.flush_ui(win_w, win_h);
                    std::string full = shot_dir + "/jukebox_album.bmp";
                    gl_renderer.save_window_screenshot_bmp(full, win_w, win_h);
                    std::printf("[JukeboxTest] Saved %s (playing_idx=%d, elapsed_ms=%u)\n",
                                full.c_str(),
                                qol::g_jukebox.playing_idx.load(),
                                qol::g_jukebox.elapsed_ms.load());
                    std::fflush(stdout);
                }
                qol::g_menu.close_menu();
                g_running = false;
            }
        }

        if (menu_shot_mode && active_frame && frame_count >= 90) {
            const char* sdir = std::getenv("CW_SHOT_DIR");
            std::string shot_dir = sdir ? sdir : "/tmp/cusa_menu_shots";
            std::filesystem::create_directories(shot_dir);
            qol::g_menu_open.store(true, std::memory_order_release);
            auto snap_page = [&](const char* fname, int pg, int ab_tab, bool jb_play) {
                qol::g_menu.page = pg;
                qol::g_menu.about_tab = ab_tab;
                qol::g_jukebox.active.store(pg == qol::MenuState::kPageJukebox, std::memory_order_release);
                if (jb_play) {
                    qol::g_menu.jukebox_selected = 1; // Surfari Monster!
                    qol::g_jukebox.request_play(1);
                    SDL_Delay(220);
                }
                int fbw2 = 0, fbh2 = 0;
                gl_renderer.render_frame(*active_frame, 1.0f, win_w, win_h, qol::g_settings, false, fbw2, fbh2);
                gl_renderer.begin_ui();
                auto pt = gl_renderer.make_ui_painter();
                qol::g_menu.render(pt, win_w, win_h, qol::g_settings, 12345u);
                gl_renderer.flush_ui(win_w, win_h);
                std::string full = shot_dir + "/" + fname;
                gl_renderer.save_window_screenshot_bmp(full, win_w, win_h);
                std::printf("[MenuShot] Saved %s (%dx%d) playing=%d\n", full.c_str(), win_w, win_h,
                            qol::g_jukebox.playing.load() ? 1 : 0);
                std::fflush(stdout);
            };
            snap_page("menu_0_settings.bmp",    qol::MenuState::kPageSettings,    0, false);
            snap_page("menu_1_unlockables.bmp", qol::MenuState::kPageUnlockables, 0, false);
            snap_page("menu_2_jukebox.bmp",     qol::MenuState::kPageJukebox,     0, true);
            snap_page("menu_3_about_0.bmp",     qol::MenuState::kPageAbout,       0, false);
            snap_page("menu_3_about_1.bmp",     qol::MenuState::kPageAbout,       1, false);
            snap_page("menu_3_about_2.bmp",     qol::MenuState::kPageAbout,       2, false);
            snap_page("menu_3_about_3.bmp",     qol::MenuState::kPageAbout,       3, false);
            qol::g_menu.close_menu();
            g_running = false;
        }

        SDL_GL_SwapWindow(window);
        stage96_fps.presented(stage96_serial, got_new_scene);

        auto now_swap = std::chrono::steady_clock::now();
        double swap_dt = std::chrono::duration<double>(now_swap - last_swap_time).count();
        // If GPU driver forced VSync OFF (swap_dt < 4ms), pace smoothly to 60Hz so GPU isn't spinning!
        if (swap_dt < 0.004) {
            SDL_Delay(14);
            now_swap = std::chrono::steady_clock::now();
            swap_dt = std::chrono::duration<double>(now_swap - last_swap_time).count();
        }
        if (swap_dt > 0.004 && swap_dt < 0.050) {
            smooth_vsync_s = smooth_vsync_s * 0.9 + swap_dt * 0.1;
        }
        last_swap_time = now_swap;

        if (!menu_active && qol::g_settings.fps_mode == qol::FPS_ORIGINAL_30 && racing17.load()) {
            std::unique_lock<std::mutex> lk17(z7c2_frame_mutex);
            ready17.wait_for(lk17, std::chrono::milliseconds(34), [&] {
                return stage96_swaps.load(std::memory_order_acquire) != stage96_serial || qol::g_menu_open.load(std::memory_order_acquire);
            });
        }
    }

    g_running = false;
    stage99z4_audio_set_paused(false);
    SDL_RemoveTimer(vblank_timer);
    gl_renderer.shutdown();
    SDL_GL_DeleteContext(gl_ctx);
    stage99z4_audio_close();

    std::fflush(nullptr); std::_Exit(0);
    return 0;
}
