// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "bindings49.h"
#include "synth_layout52.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace z2 {

inline constexpr uint64_t kRdramLastWord = 0x3ffffcull;
inline constexpr uint64_t kAiControl = 0x04500008ull;
inline constexpr uint64_t kAiDacRate = 0x04500010ull;
inline constexpr uint64_t kAiBitRate = 0x04500014ull;
inline constexpr uint64_t kSynthHeapBytes = 0x41400ull;

[[noreturn]] inline void fail(const char* detail) {
    throw std::runtime_error(detail);
}

inline bool enabled() {
    static const bool active = []() {
        const char* flag = std::getenv("CRUISN_STAGE99Z2_NATIVE_VERIFY");
        return flag != nullptr && std::strcmp(flag, "1") == 0;
    }();
    return active;
}

enum class StageId {
    Unknown,
    Init,
    Rate,
    Core,
    Alloc,
    Clear,
    List,
    Manager,
    Deep,
    Rec3,
    Rec6,
    Rec7,
    Af00,
    A854,
    B050,
    A7cc,
    Bba0,
    A8fc,
    Bfb4,
    Cb00,
    Cc10,
    Alt,
    Player,
    Link,
    Irq,
    Finalizer,
};

inline StageId identify_stage(const char* name) {
    struct Entry {
        const char* label;
        StageId id;
    };
    static constexpr Entry kTable[] = {
        {SYNTH52_FN_INIT, StageId::Init},
        {SYNTH52_FN_RATE, StageId::Rate},
        {SYNTH52_FN_CORE, StageId::Core},
        {SYNTH52_FN_ALLOC, StageId::Alloc},
        {SYNTH52_FN_CLEAR, StageId::Clear},
        {SYNTH52_FN_LIST, StageId::List},
        {SYNTH52_FN_MGR, StageId::Manager},
        {SYNTH52_FN_DEEP, StageId::Deep},
        {SYNTH52_FN_REC3, StageId::Rec3},
        {SYNTH52_FN_REC6, StageId::Rec6},
        {SYNTH52_FN_REC7, StageId::Rec7},
        {SYNTH52_FN_AF00, StageId::Af00},
        {SYNTH52_FN_A854, StageId::A854},
        {SYNTH52_FN_B050, StageId::B050},
        {SYNTH52_FN_A7CC, StageId::A7cc},
        {SYNTH52_FN_BBA0, StageId::Bba0},
        {SYNTH52_FN_A8FC, StageId::A8fc},
        {SYNTH52_FN_BFB4, StageId::Bfb4},
        {SYNTH52_FN_CB00, StageId::Cb00},
        {SYNTH52_FN_CC10, StageId::Cc10},
        {SYNTH52_FN_ALT, StageId::Alt},
        {SYNTH52_FN_PLAYER, StageId::Player},
        {SYNTH52_FN_LINK, StageId::Link},
        {SYNTH52_FN_IRQ, StageId::Irq},
        {SYNTH52_FN_FINAL, StageId::Finalizer},
    };
    for (const Entry& item : kTable) {
        if (std::strcmp(name, item.label) == 0) {
            return item.id;
        }
    }
    return StageId::Unknown;
}

struct Verifier {
    const uint8_t* memory = nullptr;
    bool complete = false;
    unsigned calls = 0;

    uint64_t expected = E9_BIND_399893A791A6BAF11C00;
    uint64_t allocs = 0;
    uint64_t clears = 0;
    uint64_t lists = 0;
    uint64_t records = 0;
    uint64_t irqcalls = 0;

    uint64_t entered = 0;
    uint64_t rate = 0;
    uint64_t core = 0;
    uint64_t deep = 0;
    uint64_t af = 0;
    uint64_t linked = 0;
    uint64_t cc = 0;
    uint64_t playercalls = 0;
    uint64_t linkcalls = 0;
    uint64_t finalcalls = 0;

    uint64_t ssp = 0;
    uint64_t clock = 0;
    uint64_t mgr = 0;
    uint64_t dcfg = 0;
    uint64_t rec3 = 0;
    uint64_t rec6 = 0;
    uint64_t rec7 = 0;
    uint64_t slot = 0;
    uint64_t obj = 0;
    uint64_t prevobj = 0;
    uint64_t a7 = 0;
    uint64_t a8 = 0;
    uint64_t cbslots = 0;
    uint64_t oldhead = 0;
    uint64_t mgr20 = 0;

    static constexpr uint64_t kPhysMask = 0x1fffffffull;
    static constexpr uint64_t kHeapStart = E9_BIND_399893A791A6BAF11C00;
    static constexpr uint64_t kHeapLimit = E9_BIND_2583F388EFE97806FBFD;

    uint32_t word(uint64_t off) const {
        const bool valid_mmio = (off == kAiControl || off == kAiDacRate || off == kAiBitRate);
        if (memory == nullptr || (off & 3ull) != 0ull || !(off <= kRdramLastWord || valid_mmio)) {
            fail("read bounds");
        }
        const uint8_t* ptr = memory + off;
        return static_cast<uint32_t>(ptr[0])
            | (static_cast<uint32_t>(ptr[1]) << 8)
            | (static_cast<uint32_t>(ptr[2]) << 16)
            | (static_cast<uint32_t>(ptr[3]) << 24);
    }

    uint32_t va_word(uint64_t va, uint64_t disp = 0) const {
        return word((va & kPhysMask) + disp);
    }

    static bool aligned_in_range(uint64_t v, uint64_t lo, uint64_t hi) {
        return v >= lo && v <= hi && (v & 3ull) == 0ull;
    }

    void on_init(uint32_t a0, uint32_t sp) {
        ++entered;
        if (entered != 1 || !aligned_in_range(a0, E9_BIND_478F3B07BFD2D8621905, E9_BIND_82D69AF9F914F9899BDF)) {
            fail("unexpected synth entry/config");
        }
        if (word(SYNTH52_OFF_HEAP_BASE) != kHeapStart
            || word(SYNTH52_OFF_HEAP_CURSOR) != kHeapStart
            || word(SYNTH52_OFF_HEAP_SIZE) != kSynthHeapBytes
            || word(SYNTH52_OFF_READY) != 0u) {
            fail("invalid initial heap or readiness");
        }
        ssp = sp;
    }

    void on_rate(uint32_t a0) {
        if (entered != 1 || rate != 0) {
            fail("rate service reached outside intended synth call");
        }
        clock = word(SYNTH52_OFF_CLOCK);
        if (clock < 40000000ull || clock > 60000000ull || a0 != 22050u) {
            fail("sample clock");
        }
        rate = 1;
    }

    void on_core(uint32_t a0) {
        ++core;
        if (entered != 1 || rate != 1 || core != 1
            || !aligned_in_range(a0, E9_BIND_478F3B07BFD2D8621905, E9_BIND_D998D5C0C9FC0A902E02)) {
            fail("unexpected core entry");
        }
        const uint64_t actual = va_word(a0, 24u);
        const uint64_t dac = word(kAiDacRate);
        const uint64_t bitrate = word(kAiBitRate);
        const uint64_t control = word(kAiControl);
        if (dac < 130u || dac > 4095u || bitrate > 15u || control != 1u
            || actual < 21900u || actual > 22200u || actual != (clock / (dac + 1u))) {
            fail("original sample rate/MMIO contract mismatch");
        }
    }

    void on_alloc(uint32_t a2, uint32_t a3, uint32_t sp) {
        if (core != 1) {
            return;
        }
        if (!aligned_in_range(sp, E9_BIND_478F3B07BFD2D8621905, E9_BIND_943E0C0041B3C1865917)
            || a2 != E9_BIND_F6DD61B5B1FE136642AA || allocs >= 256u) {
            fail("allocator argument sp");
        }
        const uint64_t elem_size = va_word(sp, 16u);
        const uint64_t bytes = static_cast<uint64_t>(a3) * elem_size;
        const uint64_t aligned = (bytes + 15ull) & ~15ull;
        const uint64_t cursor = word(SYNTH52_OFF_HEAP_CURSOR);
        if (cursor != expected
            || word(SYNTH52_OFF_HEAP_BASE) != kHeapStart
            || word(SYNTH52_OFF_HEAP_SIZE) != kSynthHeapBytes
            || bytes > kSynthHeapBytes
            || cursor + aligned > kHeapLimit) {
            fail("allocation cursor");
        }
        expected = cursor + aligned;
        ++allocs;
    }

    void on_clear(uint32_t a0, uint32_t a2) {
        if (core != 1) {
            return;
        }
        if (a0 < kHeapStart || a0 > kHeapLimit || a0 > expected || a2 > expected - a0
            || clears >= 256u || word(SYNTH52_OFF_HEAP_CURSOR) != expected) {
            fail("clear bounds dest");
        }
        ++clears;
    }

    void on_list() {
        if (core != 1) {
            return;
        }
        ++lists;
        if (lists > 256u) {
            fail("list operation cap");
        }
    }

    void on_manager(uint32_t a0, uint32_t a1) {
        mgr = a0;
        dcfg = a1;
        if (entered != 1 || core != 1 || rate != 1
            || allocs != 53u || clears != 53u || lists != 39u
            || expected != E9_BIND_6B3602EF3959CD33C60F
            || word(SYNTH52_OFF_HEAP_CURSOR) != expected
            || word(SYNTH52_OFF_READY) != 0u
            || word(SYNTH52_OFF_MGR_GLOBAL) != 0u
            || mgr != E9_BIND_339F90D556263441A6C9
            || !aligned_in_range(dcfg, E9_BIND_478F3B07BFD2D8621905, E9_BIND_D998D5C0C9FC0A902E02)) {
            fail("live core or cold finalizer contract changed");
        }
        if (va_word(dcfg, 20u) != E9_BIND_F6DD61B5B1FE136642AA) {
            fail("finalizer heap config mismatch");
        }
    }

    void on_deep(uint32_t a0, uint32_t a1) {
        if (deep != 0 || word(SYNTH52_OFF_MGR_GLOBAL) != mgr || a0 != mgr || a1 != dcfg) {
            fail("deep initializer argument mismatch");
        }
        deep = 1;
    }

    void on_rec3(uint32_t a0) {
        rec3 = a0;
        if (deep != 1 || allocs != 54u || rec3 != E9_BIND_6B3602EF3959CD33C60F
            || expected != rec3 + 32u || word(SYNTH52_OFF_HEAP_CURSOR) != expected) {
            fail("first record allocation mismatch");
        }
    }

    void on_rec6(uint32_t a0) {
        rec6 = a0;
        if (rec3 == 0 || allocs != 56u || rec6 < kHeapStart || rec6 + 76u > expected
            || va_word(rec3, 16u) != 3u || va_word(rec3, 24u) != 1u) {
            fail("type3 record invalid");
        }
    }

    void on_rec7(uint32_t a0) {
        rec7 = a0;
        if (rec6 == 0 || allocs != 58u || rec7 < kHeapStart || rec7 + 32u > expected
            || va_word(rec6, 16u) != 6u) {
            fail("type6 record invalid");
        }
    }

    void on_af00(uint32_t a0, uint32_t a1, uint32_t a2) {
        if (deep != 1 || allocs != 58u || rec7 == 0
            || a0 != rec7 || a1 != 2u || a2 != rec6
            || va_word(rec7, 16u) != 7u || va_word(rec7, 20u) != 0u) {
            fail("AF00 input mismatch");
        }
        slot = va_word(rec7, 28u);
        if (slot < kHeapStart || slot + 4u > expected || (slot & 3ull) != 0ull) {
            fail("AF00 slot invalid");
        }
        af = 1;
    }

    void on_a854(uint32_t a0, uint32_t a1) {
        prevobj = obj;
        obj = a0;
        if (af != 1 || records >= 24u || records != linked || allocs != 59u + 4u * records
            || obj < kHeapStart || obj + 0xccu > expected
            || a1 != E9_BIND_9F2F59C366B4285B9073
            || va_word(rec7, 20u) != 1u || va_word(slot, 0u) != rec6) {
            fail("A854 input mismatch");
        }
        if (va_word(rec6, 20u) != records) {
            fail("prior CB00 insertion count mismatch");
        }
        if (records > 0u) {
            if (obj != prevobj + 0xdcu || va_word(cbslots, 4u * (records - 1u)) != a8) {
                fail("record stride or prior slot mismatch");
            }
        }
    }

    void on_b050(uint32_t a0, uint32_t a1) {
        if (allocs != 61u + 4u * records || a0 != obj || a1 != 1u
            || va_word(obj, 0x30u) != E9_BIND_09C88ED14CE5B756AEF2
            || word(SYNTH52_OFF_MGR_SLOT) == 0u) {
            fail("callback result mismatch");
        }
    }

    void on_a7cc(uint32_t a0, uint32_t a1) {
        a7 = a0;
        if (allocs != 61u + 4u * records || a7 != obj + 0x48u || a7 + 0x34u > expected
            || a1 != E9_BIND_F6DD61B5B1FE136642AA) {
            fail("A7CC input mismatch");
        }
    }

    void on_bba0(uint32_t a0, uint32_t a1, uint32_t a2) {
        if (records >= 24u || allocs != 62u + 4u * records || lists != 40u + records
            || word(SYNTH52_OFF_HEAP_CURSOR) != expected || word(SYNTH52_OFF_READY) != 0u
            || a0 != a7 || a1 != 1u || a2 != obj || va_word(a7, 16u) != 1u) {
            fail("BBA0 input mismatch");
        }
        ++records;
    }

    void on_a8fc(uint32_t a0, uint32_t a1) {
        a8 = a0;
        if (records != linked + 1u || a8 != a7 + 0x34u || a8 + 0x50u > expected
            || a1 != E9_BIND_F6DD61B5B1FE136642AA) {
            fail("A8FC input mismatch");
        }
    }

    void on_bfb4(uint32_t a0, uint32_t a1, uint32_t a2) {
        if (records != linked + 1u || allocs != 59u + 4u * records
            || a0 != a8 || a1 != 1u || a2 != a7
            || word(SYNTH52_OFF_HEAP_CURSOR) != expected) {
            fail("BFB4 input mismatch");
        }
    }

    void on_cb00(uint32_t a0, uint32_t a1, uint32_t a2) {
        if (records != linked + 1u || a0 != rec6 || a1 != 2u || a2 != a8
            || va_word(rec6, 20u) != linked) {
            fail("CB00 input mismatch");
        }
        cbslots = va_word(rec6, 28u);
        if (cbslots < kHeapStart || cbslots + 96u > expected || (cbslots & 3ull) != 0ull) {
            fail("CB00 slot range");
        }
        ++linked;
    }

    void on_cc10(uint32_t a0, uint32_t a1, uint32_t a2) {
        if (records != 24u || linked != 24u || a0 != rec3 || a1 != 1u || a2 != rec7
            || va_word(rec6, 20u) != 24u || va_word(cbslots, 92u) != a8) {
            fail("final link input mismatch");
        }
        ++cc;
    }

    void on_player() {
        if (playercalls != 0 || records != 24u || linked != 24u || cc != 1u
            || allocs != 156u || clears != 53u || lists != 63u
            || expected != E9_BIND_764A181DF48575198F87
            || word(SYNTH52_OFF_HEAP_CURSOR) != expected
            || word(SYNTH52_OFF_READY) != 0u
            || word(SYNTH52_OFF_MGR_GLOBAL) != E9_BIND_339F90D556263441A6C9
            || word(SYNTH52_OFF_FINAL) != 0u
            || word(SYNTH52_OFF_STARTED) != 0u
            || va_word(rec6, 20u) != 24u) {
            fail("player state contract mismatch ready");
        }
        oldhead = word(SYNTH52_OFF_MGR_HEAD);
        mgr20 = word(SYNTH52_OFF_MGR_RATE);
        if (oldhead == E9_BIND_FAA65E59E6C0CDAFC275) {
            fail("player already linked");
        }
        playercalls = 1;
    }

    void on_link(uint32_t a0, uint32_t a1) {
        if (playercalls != 1 || linkcalls != 0
            || a0 != E9_BIND_339F90D556263441A6C9
            || a1 != E9_BIND_FAA65E59E6C0CDAFC275
            || word(SYNTH52_OFF_PLAYER_HANDLER) != E9_BIND_767629E3FB466F07919A
            || word(SYNTH52_OFF_MGR_HEAD) != oldhead) {
            fail("original player link arguments mismatch");
        }
        linkcalls = 1;
    }

    void on_irq(uint32_t a0) {
        if (linkcalls != 1 || irqcalls >= 2u
            || (irqcalls == 0u && a0 != 1u)
            || (irqcalls == 1u && a0 != 0x10001u)) {
            fail("interrupt model boundary arg");
        }
        ++irqcalls;
    }

    void on_finalizer() {
        if (playercalls != 1 || linkcalls != 1 || irqcalls != 2u || finalcalls != 0
            || word(SYNTH52_OFF_MGR_HEAD) != E9_BIND_FAA65E59E6C0CDAFC275
            || word(SYNTH52_OFF_PLAYER_NEXT) != oldhead
            || word(SYNTH52_OFF_PLAYER_MGR20) != mgr20
            || word(SYNTH52_OFF_PLAYER_HANDLER) != E9_BIND_767629E3FB466F07919A
            || word(SYNTH52_OFF_READY) != 0u) {
            fail("finalizer player registration mismatch");
        }
        finalcalls = 1;
    }

    void entry(const char* name, const uint8_t* mem, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t sp) {
        if (complete) {
            if (std::strcmp(name, SYNTH52_FN_INIT) == 0) {
                fail("repeat synth");
            }
            return;
        }
        if (mem == nullptr || (memory != nullptr && memory != mem)) {
            fail("memory identity");
        }
        memory = mem;

        switch (identify_stage(name)) {
            case StageId::Init: on_init(a0, sp); break;
            case StageId::Rate: on_rate(a0); break;
            case StageId::Core: on_core(a0); break;
            case StageId::Alloc: on_alloc(a2, a3, sp); break;
            case StageId::Clear: on_clear(a0, a2); break;
            case StageId::List: on_list(); break;
            case StageId::Manager: on_manager(a0, a1); break;
            case StageId::Deep: on_deep(a0, a1); break;
            case StageId::Rec3: on_rec3(a0); break;
            case StageId::Rec6: on_rec6(a0); break;
            case StageId::Rec7: on_rec7(a0); break;
            case StageId::Af00: on_af00(a0, a1, a2); break;
            case StageId::A854: on_a854(a0, a1); break;
            case StageId::B050: on_b050(a0, a1); break;
            case StageId::A7cc: on_a7cc(a0, a1); break;
            case StageId::Bba0: on_bba0(a0, a1, a2); break;
            case StageId::A8fc: on_a8fc(a0, a1); break;
            case StageId::Bfb4: on_bfb4(a0, a1, a2); break;
            case StageId::Cb00: on_cb00(a0, a1, a2); break;
            case StageId::Cc10: on_cc10(a0, a1, a2); break;
            case StageId::Alt: fail("unexpected alternate branch");
            case StageId::Player: on_player(); break;
            case StageId::Link: on_link(a0, a1); break;
            case StageId::Irq: on_irq(a0); break;
            case StageId::Finalizer: on_finalizer(); break;
            case StageId::Unknown: fail("unknown boundary");
        }
        ++calls;
    }

    void finish(const uint8_t* mem, uint32_t sp) {
        if (complete || memory == nullptr || memory != mem) {
            fail("return identity");
        }
        if (entered != 1 || playercalls != 1 || linkcalls != 1 || irqcalls != 2u || finalcalls != 1
            || allocs != 156u || clears != 53u || lists != 63u) {
            fail("stopped outside authentic synth return");
        }
        const uint64_t ready = word(SYNTH52_OFF_READY);
        const uint64_t final_flag = word(SYNTH52_OFF_FINAL);
        const uint64_t started = word(SYNTH52_OFF_STARTED);
        const uint64_t ctl = word(SYNTH52_OFF_CTL);
        if (ready != 1u || final_flag != 1u || started != 1u || ctl != 0u
            || sp != ssp
            || word(SYNTH52_OFF_HEAP_CURSOR) != expected
            || word(SYNTH52_OFF_MGR_HEAD) != E9_BIND_FAA65E59E6C0CDAFC275) {
            fail("original return state mismatch");
        }
        complete = true;
    }
};

inline thread_local Verifier verifier;

[[noreturn]] inline void refuse(const char* name, const std::exception& err) {
    std::fprintf(stderr, "[Stage99Z2 Refuse] %s: %s\n", name, err.what());
    std::fflush(stderr);
    std::abort();
}

template <class Ctx>
inline void entry(const char* name, const uint8_t* mem, Ctx* ctx) {
    if (!enabled()) {
        return;
    }
    try {
        verifier.entry(name, mem,
                       static_cast<uint32_t>(ctx->r4),
                       static_cast<uint32_t>(ctx->r5),
                       static_cast<uint32_t>(ctx->r6),
                       static_cast<uint32_t>(ctx->r7),
                       static_cast<uint32_t>(ctx->r29));
    } catch (const std::exception& err) {
        refuse(name, err);
    }
}

template <class Ctx>
inline void finish(const uint8_t* mem, Ctx* ctx) {
    if (!enabled()) {
        return;
    }
    try {
        verifier.finish(mem, static_cast<uint32_t>(ctx->r29));
        std::printf("[Stage99Z2 Native] synth PASS allocations=%llu clears=%llu lists=%llu records=%llu irq=%llu cursor=%08llx\n",
                    static_cast<unsigned long long>(verifier.allocs),
                    static_cast<unsigned long long>(verifier.clears),
                    static_cast<unsigned long long>(verifier.lists),
                    static_cast<unsigned long long>(verifier.records),
                    static_cast<unsigned long long>(verifier.irqcalls),
                    static_cast<unsigned long long>(verifier.expected));
        std::fflush(stdout);
    } catch (const std::exception& err) {
        refuse("return", err);
    }
}

}  // namespace z2
