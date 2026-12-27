#include "bindings49.h"
// CRUISN_AUDIO_STAGE27_GUARDED_BOOT_V1
// Native, read-only shadow of the original boot's BANK -> SSEQ registration.
// Nothing here writes guest memory, invokes guest audio functions, starts threads,
// or queues PCM. Use Stage27=shadow for the validated shadow and request trace.
#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

class Cusa27ShadowBoot {
    struct Seq {
        std::uint32_t rom_offset = 0;
        std::uint32_t bytes = 0;
        std::uint16_t tracks = 0;
        bool valid = false;
    };
    std::array<Seq, 173> seqs_{};
    std::array<std::uint32_t, 173> observed_{};
    bool ready_ = false;
    std::uint32_t total_requests_ = 0;
    int mode_ = 0;
    static std::uint16_t be16(const std::vector<std::uint8_t>& b, std::size_t p) {
        return (std::uint16_t(b[p]) << 8) | std::uint16_t(b[p + 1]);
    }
    static std::uint32_t be32(const std::vector<std::uint8_t>& b, std::size_t p) {
        return (std::uint32_t(b[p]) << 24) | (std::uint32_t(b[p+1]) << 16) |
               (std::uint32_t(b[p+2]) << 8) | std::uint32_t(b[p+3]);
    }
    static std::uint32_t guest32(const std::uint8_t* rdram, std::uint32_t guest) {
        std::uint32_t x = 0;
        // The recomp runtime keeps guest words in native-endian host memory;
        // guest address physical offsets below are known and within first 4MiB.
        std::memcpy(&x, rdram + (guest & 0x00FFFFFFu), sizeof x);
        return x;
    }
    static bool guest_ptr4m(std::uint32_t p, std::uint32_t n) {
        if ((p & 0xE0000000u) != E9_BIND_AE056E11E2EC996FFA95 &&
            (p & 0xE0000000u) != 0xA0000000u) return false;
        const std::uint64_t x = p & 0x1FFFFFFFu;
        return x + n <= 0x400000u;
    }
    static int selected_mode() {
        const char* s = std::getenv("CRUISN_AUDIO_STAGE27");
        if (!s) return 0;
        if (std::strcmp(s,"verify") == 0) return 1;
        if (std::strcmp(s,"shadow") == 0) return 2;
        return -1; // Unknown or premature bridge activation: fail closed.
    }
public:
    bool ready() const { return ready_; }
    bool boot(const std::vector<std::uint8_t>& rom, const std::uint8_t* rdram) {
        mode_ = selected_mode();
        if (mode_ == 0) return false;
        if (mode_ == -1) {
            std::printf("[AudioStage27] BLOCKED unknown/unsafe mode; use verify or shadow only\n");
            std::fflush(stdout);
            return false;
        }
        ready_ = false;
        if (!rdram || rom.size() != 8388608u) {
            std::printf("[AudioStage27] BLOCKED ROM size or guest memory missing\n");
            std::fflush(stdout);
            return false;
        }
        const std::size_t bank = 0x5C40D0u, sseq = 0x72AD50u;
        if (std::memcmp(rom.data() + bank, "SN64", 4) != 0 ||
            std::memcmp(rom.data() + sseq, "SSEQ", 4) != 0 ||
            be16(rom, sseq + 0x0E) != 173u ||
            be32(rom, sseq + 0x18) != 173u * 16u) {
            std::printf("[AudioStage27] BLOCKED original BANK/SSEQ structure mismatch\n");
            std::fflush(stdout);
            return false;
        }
        // Verify byte-swapped ROM-to-RDRAM header read without touching game RAM.
        std::array<std::uint8_t, 4> scratch{};
        for (std::size_t i = 0; i != 4; ++i) scratch[i ^ 3u] = rom[sseq + i];
        std::uint32_t decoded_magic = 0;
        std::memcpy(&decoded_magic, scratch.data(), 4);
        if (decoded_magic != 0x53534551u) { // 'SSEQ' as guest 32-bit word
            std::printf("[AudioStage27] BLOCKED ROM reader byte-order contract failed\n");
            std::fflush(stdout);
            return false;
        }
        const std::uint64_t data_base = sseq + 0x20u + 173u * 16u;
        for (std::size_t id = 0; id < seqs_.size(); ++id) {
            const std::size_t p = sseq + 0x20u + id * 16u;
            const auto tracks = be16(rom, p);
            const auto bytes = be32(rom, p + 4u);
            const auto rel = static_cast<std::int32_t>(be32(rom, p + 8u));
            if (tracks < 1u || tracks > 32u || bytes < 20u || bytes > 0x18000u || rel < 0 ||
                data_base + static_cast<std::uint32_t>(rel) + bytes > rom.size()) {
                std::printf("[AudioStage27] BLOCKED invalid sequence descriptor id=%zu\n", id);
                std::fflush(stdout);
                return false;
            }
            seqs_[id] = {static_cast<std::uint32_t>(data_base + rel), bytes, tracks, true};
        }
        const std::uint32_t heap_start = guest32(rdram, E9_BIND_D903D524F599E52126EE);
        const std::uint32_t guest_count = guest32(rdram, E9_BIND_A78C7B1E81A9843C0B96);
        const std::uint32_t resource_ptr = guest32(rdram, E9_BIND_94DD0F136BAF28A5E081);
        const std::uint32_t reader_ptr = guest32(rdram, E9_BIND_E5C4FFE955028C237E15);
        const bool heap_ok = heap_start == E9_BIND_91407AD7E7F2E655B6B3 && guest_ptr4m(heap_start, 0x41400u);
        const bool guest_registered = guest_count == 173u &&
            guest_ptr4m(resource_ptr, 173u * 16u) && guest_ptr4m(reader_ptr, 4u);
        std::printf("[AudioStage27 Boot] mode=%s shadow_records=173 reader_magic=%08X "
                    "guest_heap=%08X heap_ok=%u guest_count=%u guest_table=%08X "
                    "guest_reader=%08X guest_registered=%u\n",
                    mode_ == 2 ? "shadow" : "verify", decoded_magic, heap_start,
                    heap_ok ? 1u : 0u, guest_count, resource_ptr, reader_ptr,
                    guest_registered ? 1u : 0u);
        // The shadow is a validated, independent native view of the ROM data.
        // This does not set the game's resource count or mark its scheduler ready.
        ready_ = (mode_ == 2 && heap_ok);
        std::printf("[AudioStage27] shadow=%s original_audio=%s bridge=LOCKED "
                    "(guest reader/queues/tick unverified)\n",
                    ready_ ? "READY" : "NOT_READY", guest_registered ? "registered" : "NOT_REGISTERED");
        std::fflush(stdout);
        return ready_;
    }
    void request(std::uint32_t id, std::uint32_t source, std::uint32_t guest_valid) {
        if (mode_ != 2 || !ready_ || id >= seqs_.size() || !seqs_[id].valid) return;
        const std::uint32_t total = ++total_requests_;
        const std::uint32_t n = ++observed_[id];
        if (n == 1u || n == 2u || (n <= 16384u && (n & (n-1u)) == 0u)) {
            const Seq& s = seqs_[id];
            std::printf("[AudioStage27 Request] sid=%u n=%u total=%u tracks=%u "
                        "seq_rom=%06X bytes=%u request_a0=%08X guest_valid=%u "
                        "bridge=LOCKED\n",
                        id, n, total, s.tracks, s.rom_offset, s.bytes, source,
                        guest_valid ? 1u : 0u);
            std::fflush(stdout);
        }
    }
};
