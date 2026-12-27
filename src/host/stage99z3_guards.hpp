// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "audio_layout52.h"
#include "bindings49.h"
#include "stage99z1_boot.hpp"
#include "stage99z2_synth.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <vector>

namespace z3 {

using z1::U;
using z1::check;

inline bool enabled() {
    static const bool active = []() {
        const char* flag = std::getenv("CRUISN_STAGE99Z3_NATIVE_VERIFY");
        return flag != nullptr && std::strcmp(flag, "1") == 0;
    }();
    return active;
}

inline std::atomic<bool> armed{false};

struct Read {
    U off = 0;
    U dst = 0;
    U len = 0;
    bool active = false;
};

struct ExpectedSpan {
    U rom_off;
    U guest_dst;
    U byte_len;
};

struct Verifier {
    unsigned bank = 0;
    unsigned seq = 0;
    unsigned payload = 0;
    unsigned postboot = 0;
    unsigned requests = 0;
    unsigned validators = 0;
    unsigned accepted = 0;
    bool finished = false;
    std::vector<uint8_t> rom{};

    Read begin(const uint8_t* rdram, unsigned step, const z1::Plan& plan, U off, U dst, U len) {
        static constexpr ExpectedSpan kBankReads[5] = {
            {AUDIO52_BANK_HDR_OFF, E9_BIND_365B1B8236DC7B688C39, AUDIO52_BANK_HDR_LEN},
            {AUDIO52_BANK_SUB_OFF, E9_BIND_3747F1776B74B9849B39, AUDIO52_BANK_SUB_LEN},
            {AUDIO52_BANK_HDR_OFF, E9_BIND_365B1B8236DC7B688C39, AUDIO52_BANK_HDR_LEN},
            {AUDIO52_BANK_SUB_OFF, E9_BIND_3747F1776B74B9849B39, AUDIO52_BANK_SUB_LEN},
            {AUDIO52_BANK_BODY_OFF, E9_BIND_764A181DF48575198F87, AUDIO52_BANK_BODY_LEN},
        };
        static constexpr ExpectedSpan kSeqReads[3] = {
            {AUDIO52_SEQ_HDR_OFF, E9_BIND_233771463D18E2CC6249, AUDIO52_SEQ_HDR_LEN},
            {AUDIO52_SEQ_HDR_OFF, E9_BIND_233771463D18E2CC6249, AUDIO52_SEQ_HDR_LEN},
            {AUDIO52_SEQ_ROWS_OFF, E9_BIND_99F56CB4E0C75F5C1FFF, AUDIO52_SEQ_ROWS_LEN},
        };

        if (step >= 4u) {
            return Read{0u, 0u, 0u, false};
        }
        if (step == 0u) {
            check(bank < 5u
                      && off == kBankReads[bank].rom_off
                      && dst == kBankReads[bank].guest_dst
                      && len == kBankReads[bank].byte_len,
                  "bank read order/arguments");
        } else if (step == 1u) {
            check(bank == 5u && seq < 3u
                      && off == kSeqReads[seq].rom_off
                      && dst == kSeqReads[seq].guest_dst
                      && len == kSeqReads[seq].byte_len,
                  "sequence read order/arguments");
        } else if (step == 3u) {
            check(bank == 5u && seq == 3u && payload < plan.rows.size(), "preload read order");
            const z1::Row& row = plan.rows[payload];
            const U expected_cursor = z1::start + ((plan.size + 15u) & ~15u);
            check(off == row.off && dst == row.dst && len == row.len
                      && z1::word(rdram, E9_BIND_470497197B0E16772248) == expected_cursor,
                  "preload read arguments/cursor");
        } else {
            check(false, "unexpected read before sizing");
        }
        z1::phys(dst, len);
        return Read{off, dst, len, true};
    }

    void end(const uint8_t* rdram, unsigned step, Read active_read, U actual_len, const std::vector<uint8_t>& image) {
        if (!active_read.active) {
            return;
        }
        check(actual_len == active_read.len, "short ROM read");
        z1::equal(rdram, active_read.dst, image, active_read.off, active_read.len);
        if (step == 0u) {
            ++bank;
        } else if (step == 1u) {
            ++seq;
        } else if (step == 3u) {
            ++payload;
        } else {
            check(false, "read stage changed");
        }
    }

    void post(const uint8_t* rdram) {
        check(rdram != nullptr && postboot == 0u, "postboot repeat");
        postboot = 1u;
    }

    void request() {
        check(requests < 100u, "startup request limit");
        ++requests;
    }

    int validator(const uint8_t* rdram, U seq_id) {
        check(validators < 100u, "startup validator limit");
        check(z1::word(rdram, E9_BIND_1C58628ECFD683066004) == AUDIO52_SEQ_COUNT
                  && z1::word(rdram, E9_BIND_1FF33049583156B00F6D) == E9_BIND_F75524B4AA6275C5E2BD
                  && z1::word(rdram, E9_BIND_E9B02B80C07EC828A267) == E9_BIND_365B1B8236DC7B688C39
                  && z1::word(rdram, E9_BIND_3AAE6AFFFABCA1CDB717) == z1::table,
              "validator graph");
        const U entry_ptr = (seq_id < AUDIO52_SEQ_COUNT)
                                ? z1::word(rdram, z1::table + seq_id * 16u + 12u)
                                : 0u;
        check(entry_ptr == 0u || (entry_ptr >= z1::start && entry_ptr < z1::tail), "validator pointer");
        return entry_ptr != 0u ? 1 : 0;
    }

    void validated(int expected, U actual) {
        check(expected >= 0 && actual == static_cast<U>(expected), "validator return");
        ++validators;
        accepted += actual;
    }

    void handoff() {
        check(!finished
                  && bank == 5u
                  && seq == 3u
                  && payload == AUDIO52_PRELOAD_ROWS
                  && postboot == 1u
                  && requests > 0u && requests < 100u
                  && validators > 0u && validators < 100u
                  && accepted > 0u,
              "startup read/handoff contract");
        finished = true;
    }
};

extern thread_local Verifier live;

[[noreturn]] inline void refuse(const char* where, const char* why) {
    std::fprintf(stderr, "[Stage99Z3 Refuse] %s: %s\n", where, why);
    std::fflush(stderr);
    std::abort();
}

template <class Fn>
inline void guarded(const char* where, Fn&& action) {
    try {
        action();
    } catch (const std::exception& err) {
        refuse(where, err.what());
    }
}

inline bool boot_scope(const uint8_t* rdram) {
    return enabled() && z2::verifier.complete && z2::verifier.memory == rdram;
}

inline Read read_begin(const uint8_t* rdram, U off, U dst, U len) {
    Read span{};
    if (!boot_scope(rdram) || z1::live().step >= 4u) {
        return span;
    }
    guarded("read entry", [&]() {
        span = live.begin(rdram, z1::live().step, z1::live().p, off, dst, len);
        if (live.rom.empty()) {
            live.rom = z1::read_rom();
        }
        check(span.off <= live.rom.size() && span.len <= live.rom.size() - span.off, "ROM read bounds");
    });
    return span;
}

inline void read_end(const uint8_t* rdram, Read span, U actual_len) {
    if (!span.active) {
        return;
    }
    guarded("read return", [&]() {
        live.end(rdram, z1::live().step, span, actual_len, live.rom);
    });
}

inline void postboot(const uint8_t* rdram) {
    if (boot_scope(rdram) && z1::live().step == 5u && live.postboot == 0u) {
        guarded("postboot", [&]() { live.post(rdram); });
    }
}

inline void request(const uint8_t* rdram) {
    if (boot_scope(rdram) && z1::live().step == 5u) {
        guarded("request", [&]() { live.request(); });
    }
}

inline int validator(const uint8_t* rdram, U seq_id) {
    int expected = -1;
    if (boot_scope(rdram) && z1::live().step == 5u) {
        guarded("validator entry", [&]() { expected = live.validator(rdram, seq_id); });
    }
    return expected;
}

inline void validated(int expected, U actual) {
    if (expected >= 0) {
        guarded("validator return", [&]() { live.validated(expected, actual); });
    }
}

inline void dependency(const char* name, bool runtime, bool before, bool early, U a0, U a1, U a2, U a3) {
    if (!enabled()) {
        return;
    }
    const unsigned step = z1::live().step;
    const bool after = armed.load(std::memory_order_acquire);
    const bool blocked = (runtime && after)
        || (before && step == 5u && !after)
        || (early && !after && z2::verifier.complete && step < 4u);
    if (blocked) {
        std::fprintf(stderr, "[Stage99Z3 Dependency] %s args=%08x,%08x,%08x,%08x\n", name, a0, a1, a2, a3);
        refuse(name, "unsupported original dependency");
    }
}

inline void handoff(const uint8_t* rdram) {
    if (!enabled()) {
        return;
    }
    guarded("handoff", [&]() {
        check(z1::live().step == 6u && boot_scope(rdram) && !armed.load(), "handoff order");
        live.handoff();
        std::vector<uint8_t>().swap(live.rom);
        armed.store(true, std::memory_order_release);
        std::printf("[Stage99Z3 Native] startup PASS bank=%u sequence=%u preload=%u postboot=%u requests=%u validators=%u accepted=%u\n",
                    live.bank, live.seq, live.payload, live.postboot, live.requests, live.validators, live.accepted);
        std::fflush(stdout);
    });
}

}  // namespace z3
