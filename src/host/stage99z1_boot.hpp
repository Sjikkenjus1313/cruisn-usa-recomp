// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "audio_layout52.h"
#include "bindings49.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace z1 {

using U = uint32_t;

inline constexpr U table = E9_BIND_99F56CB4E0C75F5C1FFF;
inline constexpr U start = E9_BIND_5467BC5F35ACD3CE6D54;
inline constexpr U tail = E9_BIND_4A2F96B8851871D92143;
inline constexpr U limit = E9_BIND_2583F388EFE97806FBFD;
inline constexpr U romtable = AUDIO52_SEQ_ROWS_OFF;
inline constexpr U romdata = AUDIO52_SEQ_DATA_OFF;
inline constexpr U tablebytes = AUDIO52_SEQ_ROWS_LEN;

inline void check(bool condition, const char* detail) {
    if (!condition) {
        throw std::runtime_error(detail);
    }
}

inline U phys(U guest_addr, U length) {
    constexpr U rdram_base = E9_BIND_AE056E11E2EC996FFA95;
    check(guest_addr >= rdram_base && guest_addr <= limit && length <= limit - guest_addr, "guest range");
    return guest_addr - rdram_base;
}

inline uint8_t byte(const uint8_t* rdram, U guest_addr) {
    return rdram[phys(guest_addr, 1u) ^ 3u];
}

inline U word(const uint8_t* rdram, U guest_addr) {
    check((guest_addr & 3u) == 0u, "guest word alignment");
    const U offset = phys(guest_addr, 4u);
    return static_cast<U>(rdram[offset])
        | (static_cast<U>(rdram[offset + 1u]) << 8)
        | (static_cast<U>(rdram[offset + 2u]) << 16)
        | (static_cast<U>(rdram[offset + 3u]) << 24);
}

inline U be(const std::vector<uint8_t>& rom, size_t offset, unsigned width) {
    check(width <= 4u && offset <= rom.size() && width <= rom.size() - offset, "ROM bounds");
    U value = 0;
    for (unsigned i = 0; i < width; ++i) {
        value = (value << 8) | static_cast<U>(rom[offset + i]);
    }
    return value;
}

inline void equal(const uint8_t* rdram, U guest_dst, const std::vector<uint8_t>& rom, size_t rom_off, U count) {
    phys(guest_dst, count);
    check(rom_off <= rom.size() && count <= rom.size() - rom_off, "ROM range");
    for (U idx = 0; idx < count; ++idx) {
        check(byte(rdram, guest_dst + idx) == rom[rom_off + idx], "guest ROM byte mismatch");
    }
}

struct Track {
    U p;
    U count;
};

struct Row {
    U id;
    U ptr;
    U dst;
    U off;
    U len;
    std::vector<Track> tracks;
};

struct Plan {
    U size = 0;
    U used = 0;
    std::vector<Row> rows;
};

inline Plan plan(const std::vector<uint8_t>& rom, U track_cap) {
    check(track_cap > 0u && track_cap <= 65535u, "track cap");
    Plan out{};
    for (U row_id = 0; row_id < AUDIO52_PRELOAD_LIMIT; ++row_id) {
        const size_t entry_off = static_cast<size_t>(romtable) + static_cast<size_t>(row_id) * 16u;
        const U tracks = be(rom, entry_off, 2u);
        const U mode = be(rom, entry_off + 2u, 1u);
        const U payload_len = be(rom, entry_off + 4u, 4u);
        const U rel_off = be(rom, entry_off + 8u, 4u);
        check(be(rom, entry_off + 12u, 4u) == 0u, "ROM descriptor pointer nonzero");
        if (tracks > track_cap) {
            continue;
        }
        check(mode == 0u && tracks != 0u && payload_len != 0u, "unsupported preload descriptor");

        const uint64_t abs_off = static_cast<uint64_t>(romdata) + rel_off;
        check(abs_off <= rom.size() && payload_len <= rom.size() - abs_off && abs_off <= UINT32_MAX,
              "payload ROM bounds");
        check(out.used <= limit - start && ((start + out.used) & 3u) == 0u, "pointer array alignment");

        const uint64_t ptr_array = static_cast<uint64_t>(start) + out.used;
        const uint64_t aligned_meta = (12ull * tracks + 7ull) & ~7ull;
        const uint64_t payload_dst = (ptr_array + 12ull * tracks + 7ull) & ~7ull;
        check(payload_dst <= limit && payload_len <= limit - payload_dst, "preload heap bounds");

        const uint64_t entry_bytes = aligned_meta + payload_len;
        check(entry_bytes <= static_cast<uint64_t>(limit - start - out.size), "preload size bounds");

        Row entry{row_id, static_cast<U>(ptr_array), static_cast<U>(payload_dst), static_cast<U>(abs_off), payload_len, {}};
        U cursor = 0;
        for (U t = 0; t < tracks; ++t) {
            check(cursor <= payload_len && 20u <= payload_len - cursor, "track header bounds");
            const U event_count = be(rom, static_cast<size_t>(abs_off) + cursor + 14u, 2u);
            const U body_len = be(rom, static_cast<size_t>(abs_off) + cursor + 16u, 4u);
            const uint64_t next_pos = static_cast<uint64_t>(cursor) + 20ull + 4ull * event_count + body_len;
            check(event_count < 32768u && next_pos <= payload_len, "track body bounds");
            entry.tracks.push_back(Track{cursor, event_count});
            cursor = static_cast<U>(next_pos);
        }

        out.size += static_cast<U>(entry_bytes);
        out.used = static_cast<U>(payload_dst + payload_len - start);
        out.rows.push_back(std::move(entry));
    }
    const U aligned_total = (out.size + 15u) & ~15u;
    check(!out.rows.empty() && out.size != 0u && out.used <= aligned_total, "preload plan");
    return out;
}

struct Verifier {
    unsigned step = 0;
    const uint8_t* mem = nullptr;
    Plan p{};
    std::vector<uint8_t> rom{};

    void stage(const uint8_t* rdram, unsigned expected_step) {
        check(rdram != nullptr && step == expected_step && (expected_step == 0u || rdram == mem),
              "boundary order or memory identity");
    }

    void bank(const uint8_t* rdram) {
        stage(rdram, 0u);
        check(word(rdram, E9_BIND_C7B5533EE69D26A0E4BE) == 1u
                  && word(rdram, E9_BIND_F5E6BFC4E86390F78765) == 1u
                  && word(rdram, E9_BIND_470497197B0E16772248) == table,
              "bank boundary");
        mem = rdram;
        step = 1u;
    }

    void sequence(const uint8_t* rdram, std::vector<uint8_t> image) {
        stage(rdram, 1u);
        check(word(rdram, E9_BIND_1C58628ECFD683066004) == AUDIO52_SEQ_COUNT
                  && word(rdram, E9_BIND_F3B117AAD334B530C3AF) == 1u
                  && word(rdram, E9_BIND_128A268D287BA63BEDF3) == 0u
                  && word(rdram, E9_BIND_3AAE6AFFFABCA1CDB717) == table
                  && word(rdram, E9_BIND_470497197B0E16772248) == start,
              "sequence boundary");
        equal(rdram, table, image, romtable, tablebytes);
        p = plan(image, word(rdram, E9_BIND_B4AEC541D005DE5705B4));
        check(p.rows.size() == AUDIO52_PRELOAD_ROWS
                  && p.size == AUDIO52_PRELOAD_BYTES
                  && p.used == AUDIO52_PRELOAD_BYTES,
              "verified preload fixture changed");
        rom = std::move(image);
        step = 2u;
    }

    void sizing(const uint8_t* rdram, U actual_bytes) {
        stage(rdram, 2u);
        check(actual_bytes == p.size && word(rdram, E9_BIND_470497197B0E16772248) == start,
              "original preload sizing");
        step = 3u;
    }

    void preload(const uint8_t* rdram) {
        stage(rdram, 3u);
        const U aligned_end = start + ((p.size + 15u) & ~15u);
        check(word(rdram, E9_BIND_1C58628ECFD683066004) == AUDIO52_SEQ_COUNT
                  && word(rdram, E9_BIND_F3B117AAD334B530C3AF) == 1u
                  && word(rdram, E9_BIND_128A268D287BA63BEDF3) == 0u
                  && word(rdram, E9_BIND_470497197B0E16772248) == aligned_end,
              "preload boundary");
        size_t planned_idx = 0;
        for (U id = 0; id < AUDIO52_SEQ_COUNT; ++id) {
            const U desc_va = table + id * 16u;
            equal(rdram, desc_va, rom, static_cast<size_t>(romtable) + static_cast<size_t>(id) * 16u, 12u);
            const Row* matched = (planned_idx < p.rows.size() && p.rows[planned_idx].id == id)
                                     ? &p.rows[planned_idx++]
                                     : nullptr;
            check(word(rdram, desc_va + 12u) == (matched ? matched->ptr : 0u), "descriptor pointer");
            if (matched != nullptr) {
                for (U t = 0; t < matched->tracks.size(); ++t) {
                    const Track tr = matched->tracks[t];
                    const U slot_va = matched->ptr + 12u * t;
                    const U hdr_va = matched->dst + tr.p;
                    check(word(rdram, slot_va) == hdr_va
                              && word(rdram, slot_va + 4u) == hdr_va + 20u
                              && word(rdram, slot_va + 8u) == hdr_va + 20u + 4u * tr.count,
                          "track pointer graph");
                }
                equal(rdram, matched->dst, rom, matched->off, matched->len);
            }
        }
        step = 4u;
    }

    void boot(const uint8_t* rdram, U sp) {
        stage(rdram, 4u);
        check(word(rdram, E9_BIND_99FD0E519DFDB835387C) == tail
                  && word(rdram, E9_BIND_470497197B0E16772248) == E9_BIND_F8FC9AA1716785379A79
                  && word(rdram, E9_BIND_C7B5533EE69D26A0E4BE) == 1u
                  && word(rdram, E9_BIND_1C58628ECFD683066004) == AUDIO52_SEQ_COUNT
                  && sp == E9_BIND_7D6B58F5F54214134575,
              "boot return state");
        for (const Row& entry : p.rows) {
            check(word(rdram, table + entry.id * 16u + 12u) == entry.ptr, "boot descriptor pointer");
        }
        step = 5u;
        std::vector<uint8_t>().swap(rom);
        p = Plan{};
    }

    void handoff(const uint8_t* rdram, U handle) {
        stage(rdram, 5u);
        check(handle == 1u
                  && word(rdram, E9_BIND_C7B5533EE69D26A0E4BE) == 1u
                  && word(rdram, E9_BIND_3D90441A5BB804CAD532) == 0u
                  && word(rdram, E9_BIND_339F90D556263441A6C9) == E9_BIND_FAA65E59E6C0CDAFC275
                  && word(rdram, E9_BIND_470497197B0E16772248) == E9_BIND_F8FC9AA1716785379A79,
              "handoff graph");
        step = 6u;
    }
};

inline bool enabled() {
    static const bool active = []() {
        const char* flag = std::getenv("CRUISN_STAGE99Z1_NATIVE_VERIFY");
        return flag != nullptr && std::strcmp(flag, "1") == 0;
    }();
    return active;
}

inline Verifier& live() {
    static thread_local Verifier instance;
    return instance;
}

inline std::vector<uint8_t> read_rom() {
    std::ifstream stream("cruisn.z64", std::ios::binary | std::ios::ate);
    check(static_cast<bool>(stream), "open verified ROM");
    const std::streamoff size = stream.tellg();
    check(size >= static_cast<std::streamoff>(romdata)
              && size <= static_cast<std::streamoff>(64 * 1024 * 1024),
          "ROM size");
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    stream.seekg(0);
    check(static_cast<bool>(stream.read(reinterpret_cast<char*>(bytes.data()), size)), "ROM read");
    return bytes;
}

template <typename Fn>
inline void guard(const char* label, Fn&& action) {
    if (!enabled()) {
        return;
    }
    try {
        action(live());
        std::printf("[Stage99Z1 Native] %s PASS\n", label);
        std::fflush(stdout);
    } catch (const std::exception& err) {
        std::fprintf(stderr, "[Stage99Z1 Refuse] %s: %s\n", label, err.what());
        std::fflush(stderr);
        std::abort();
    }
}

}  // namespace z1
