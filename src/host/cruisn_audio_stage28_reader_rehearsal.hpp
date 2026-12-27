#include "bindings49.h"
// CRUISN_AUDIO_STAGE28_READER_REHEARSAL_V1
// Exercising the original N64 big-endian ROM->guest-memory read layout
// on an isolated 4MiB COPY of RDRAM. Never writes live RDRAM.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

class Cusa28ReaderRehearsal {
    static constexpr std::size_t kRam=0x400000u, kRom=0x800000u;
    static constexpr std::uint32_t kHeap=E9_BIND_91407AD7E7F2E655B6B3;
    static constexpr std::uint32_t kSeqDst=E9_BIND_91407AD7E7F2E655B6B3; // scratch-only test layout
    static constexpr std::uint32_t kBankDst=E9_BIND_2F333BEDDBC0F40DDDDD; // scratch-only test layout
    static constexpr std::size_t kSeqRom=0x72AD50u, kBankRom=0x5C40D0u;
    static constexpr std::size_t kSeqBytes=0x20u+173u*16u;
    static std::uint16_t be16(const std::vector<std::uint8_t>& b,std::size_t x) {
        return (std::uint16_t(b[x])<<8)|std::uint16_t(b[x+1]);
    }
    static std::uint32_t be32(const std::vector<std::uint8_t>& b,std::size_t x) {
        return (std::uint32_t(b[x])<<24)|(std::uint32_t(b[x+1])<<16)|
               (std::uint32_t(b[x+2])<<8)|std::uint32_t(b[x+3]);
    }
    static std::uint32_t guest32(const std::uint8_t* m,std::uint32_t a) {
        std::uint32_t v=0;
        std::memcpy(&v,m+(a&0x003fffffu),4);
        return v;
    }
    static std::uint16_t guest16(const std::uint8_t* m,std::uint32_t a) {
        std::uint16_t v=0;
        std::memcpy(&v,m+((a&0x003fffffu)^2u),2);
        return v;
    }
    static bool read_rom_into_copy(const std::vector<std::uint8_t>& rom,
                                   std::vector<std::uint8_t>& copy,
                                   std::size_t src,std::uint32_t dst,std::size_t n) {
        const std::size_t p=dst&0x1fffffffu;
        if(src>rom.size() || n>rom.size()-src || p>copy.size() ||
           n>copy.size()-p || (p&3u)!=0u || (n&3u)!=0u) return false;
        for(std::size_t i=0;i<n;++i) copy[(p+i)^3u]=rom[src+i];
        return true;
    }
    static bool check_records(const std::vector<std::uint8_t>& rom,
                              const std::uint8_t* copy,std::uint32_t base) {
        if(guest32(copy,base)!=0x53534551u ||
           guest16(copy,base+0x0eu)!=173u ||
           guest32(copy,base+0x18u)!=173u*16u) return false;
        const std::uint64_t data=kSeqRom+kSeqBytes;
        for(std::size_t id=0;id<173u;++id) {
            const std::uint32_t ptr=base+0x20u+std::uint32_t(id*16u);
            const std::size_t rp=kSeqRom+0x20u+id*16u;
            const auto tracks=guest16(copy,ptr);
            const auto bytes=guest32(copy,ptr+4u);
            const auto rel=guest32(copy,ptr+8u);
            if(tracks<1u || tracks>32u || bytes<20u || bytes>0x18000u ||
               tracks!=be16(rom,rp) || bytes!=be32(rom,rp+4u) ||
               rel!=be32(rom,rp+8u) ||
               data+std::uint64_t(rel)+bytes>rom.size()) return false;
        }
        return true;
    }
    static int mode() {
        const char* s=std::getenv("CRUISN_AUDIO_STAGE28");
        if(!s) return 0;
        if(std::strcmp(s,"verify")==0) return 1;
        if(std::strcmp(s,"rehearse")==0) return 2;
        return -1; // fail closed, never allow commit/bridge
    }
public:
    bool run(const std::vector<std::uint8_t>& rom,const std::uint8_t* rdram) {
        const int m=mode();
        if(m==0)return false;
        if(m<0){std::puts("[AudioStage28] BLOCKED unknown mode; allowed: verify, rehearse");return false;}
        if(!rdram || rom.size()!=kRom ||
           std::memcmp(rom.data()+kSeqRom,"SSEQ",4)!=0 ||
           std::memcmp(rom.data()+kBankRom,"SN64",4)!=0 ||
           be16(rom,kSeqRom+0x0e)!=173u ||
           be32(rom,kSeqRom+0x18)!=173u*16u ||
           guest32(rdram,E9_BIND_D903D524F599E52126EE)!=kHeap) {
            std::puts("[AudioStage28] BLOCKED ROM signature or original guest heap mismatch");
            return false;
        }
        const std::uint32_t live_count=guest32(rdram,E9_BIND_A78C7B1E81A9843C0B96);
        const std::uint32_t live_table=guest32(rdram,E9_BIND_94DD0F136BAF28A5E081);
        const std::uint32_t live_reader=guest32(rdram,E9_BIND_E5C4FFE955028C237E15);
        std::printf("[AudioStage28 Preconditions] mode=%s live_count=%u live_bank=%08X live_reader=%08X heap=%08X\n",
                    m==2?"rehearse":"verify",live_count,live_table,live_reader,kHeap);
        if(m==1)return true;
        // Independently cloned RAM: all copy and endian conversion happens there.
        std::vector<std::uint8_t> clone(rdram,rdram+kRam);
        const bool read_ok=read_rom_into_copy(rom,clone,kSeqRom,kSeqDst,kSeqBytes) &&
                           read_rom_into_copy(rom,clone,kBankRom,kBankDst,0x20u);
        const bool magic_ok=read_ok && guest32(clone.data(),kBankDst)==0x534e3634u &&
                            guest32(clone.data(),kSeqDst)==0x53534551u;
        const bool descriptors_ok=magic_ok && check_records(rom,clone.data(),kSeqDst);
        // Only the CLONE is touched; original guest count/reader/driver untouched.
        const bool guest_untouched=guest32(rdram,E9_BIND_A78C7B1E81A9843C0B96)==live_count &&
                                   guest32(rdram,E9_BIND_94DD0F136BAF28A5E081)==live_table &&
                                   guest32(rdram,E9_BIND_E5C4FFE955028C237E15)==live_reader;
        std::printf("[AudioStage28 Transaction] clone_only=1 rom_reader=%s bank_magic=%08X seq_magic=%08X "
                    "records=%u endian=%s live_untouched=%u guest_commit=LOCKED mixer=LOCKED\n",
                    read_ok?"OK":"FAILED",read_ok?guest32(clone.data(),kBankDst):0u,
                    read_ok?guest32(clone.data(),kSeqDst):0u,
                    descriptors_ok?173u:0u,descriptors_ok?"PASS":"FAIL",
                    guest_untouched?1u:0u);
        std::fflush(stdout);
        return descriptors_ok && guest_untouched;
    }
};
