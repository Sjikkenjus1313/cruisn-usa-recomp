#include "bindings49.h"
// CRUISN_AUDIO_STAGE29_ORIGINAL_VALIDATOR_REPLAY_V1
// Execute the actual N64Recomp validator on a detached RAM clone only.
// This creates a *test scaffold* for the expected driver/table pointer chain;
// it is NOT a replacement for the original audio initialization, synth, or DMA.
#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

class Cusa29ValidatorReplay {
    static constexpr std::size_t kRam=0x400000u, kRom=0x800000u;
    static constexpr std::uint32_t kHeap=E9_BIND_91407AD7E7F2E655B6B3;
    static constexpr std::uint32_t kDriver=E9_BIND_853EEE514203A150D9C3;
    static constexpr std::uint32_t kContext=E9_BIND_F5A2C93605ABC95D75F1;
    static constexpr std::uint32_t kTable=E9_BIND_74C0AE78002E1A1F1835;
    static constexpr std::uint32_t kSamples=E9_BIND_22B0183E78D80B06BF8C;
    static constexpr std::uint32_t kSseqScratch=E9_BIND_91407AD7E7F2E655B6B3;
    static constexpr std::uint32_t kBankScratch=E9_BIND_2F333BEDDBC0F40DDDDD;
    static constexpr std::size_t kBankRom=0x5C40D0u, kSseqRom=0x72AD50u;
    static constexpr std::size_t kEntries=173u, kDescBytes=kEntries*16u;
    static constexpr std::array<std::uint32_t,4> kSelected={118u,119u,159u,169u};
    using OriginalValidator=std::uint32_t(*)(std::uint8_t*,std::uint32_t);
    static int mode() {
        const char* s=std::getenv("CRUISN_AUDIO_STAGE29");
        if(!s)return 0;
        if(std::strcmp(s,"observe")==0)return 1;
        if(std::strcmp(s,"replay")==0)return 2;
        return -1;
    }
    static bool ptr(std::uint32_t addr,std::uint32_t bytes=4u){
        if((addr & 0xE0000000u)!=E9_BIND_AE056E11E2EC996FFA95 &&
           (addr & 0xE0000000u)!=0xA0000000u)return false;
        const std::uint64_t x=addr&0x1FFFFFFFu;
        return x+bytes<=kRam && (addr&3u)==0u;
    }
    static bool load32(const std::uint8_t* mem,std::uint32_t a,std::uint32_t &out){
        if(!ptr(a))return false;
        std::memcpy(&out,mem+(a&0x003fffffu),4);
        return true;
    }
    static bool store32(std::vector<std::uint8_t>& m,std::uint32_t a,std::uint32_t v){
        if(!ptr(a))return false;
        std::memcpy(m.data()+(a&0x003fffffu),&v,4);
        return true;
    }
    static std::uint16_t be16(const std::vector<std::uint8_t>& v,std::size_t p){
        return (std::uint16_t(v[p])<<8)|std::uint16_t(v[p+1]);
    }
    static std::uint32_t be32(const std::vector<std::uint8_t>& v,std::size_t p){
        return (std::uint32_t(v[p])<<24)|(std::uint32_t(v[p+1])<<16)|
               (std::uint32_t(v[p+2])<<8)|std::uint32_t(v[p+3]);
    }
    static bool rom_to_clone(const std::vector<std::uint8_t>& rom,
                             std::vector<std::uint8_t>& clone,
                             std::size_t rompos,std::uint32_t guest,std::size_t bytes){
        if(rompos>rom.size()||bytes>rom.size()-rompos||
           !ptr(guest,static_cast<std::uint32_t>(bytes))||(bytes&3u)!=0u)return false;
        const std::size_t off=guest&0x003fffffu;
        for(std::size_t i=0;i<bytes;++i)clone[(off+i)^3u]=rom[rompos+i];
        return true;
    }
    static bool selected(std::size_t sid){
        for(auto v:kSelected)if(v==sid)return true;
        return false;
    }
    // Safe inspection of the original game's live manager state. Never dereference
    // a pointer without validating the 4MiB guest-RDRAM range first.
    static void observe(const std::uint8_t* live){
        std::uint32_t count=0,top=0,drv=0,table=0,entry=0,reader=0;
        const bool known=load32(live,E9_BIND_A78C7B1E81A9843C0B96,count)&&
                         load32(live,E9_BIND_E84AB277D9A213FD1EB8,top)&&
                         load32(live,E9_BIND_E5C4FFE955028C237E15,reader);
        const bool graph=known&&load32(live,top+12u,drv)&&
                         load32(live,drv+32u,table)&&
                         load32(live,table+159u*16u+12u,entry);
        std::printf("[AudioStage29 Live] count=%u root=%08X driver_context=%08X "
                    "table=%08X sid159_entry=%08X reader=%08X graph_safe=%u "
                    "writes=NONE\n",count,top,drv,table,entry,reader,graph?1u:0u);
    }
    static bool build_test_scaffold(const std::vector<std::uint8_t>& rom,
                                    std::vector<std::uint8_t>& clone){
        if(!rom_to_clone(rom,clone,kBankRom,kBankScratch,0x20u)||
           !rom_to_clone(rom,clone,kSseqRom,kSseqScratch,0x20u+kDescBytes))return false;
        std::uint32_t bank=0,seq=0,count=0,bytes=0;
        if(!load32(clone.data(),kBankScratch,bank)||
           !load32(clone.data(),kSseqScratch,seq)||
           !load32(clone.data(),kSseqScratch+0x18u,bytes)||
           bank!=0x534E3634u||seq!=0x53534551u||bytes!=kDescBytes||
           be16(rom,kSseqRom+0x0Eu)!=kEntries)return false;
        // ROM-derived sequence metadata in an isolated table, with only four
        // test IDs provided with nonzero resource handles. +0xC is a test
        // pointer, not the game's authentic loader-allocated sound handle.
        for(std::size_t sid=0;sid<kEntries;++sid){
            const auto src=kSseqRom+0x20u+sid*16u;
            const auto dst=kTable+static_cast<std::uint32_t>(sid*16u);
            const auto tracks=be16(rom,src);
            const auto n=be32(rom,src+4u);
            const auto rel=be32(rom,src+8u);
            const auto data=kSseqRom+0x20u+kDescBytes+std::uint64_t(rel);
            if(tracks==0||tracks>32||n<20||n>0x18000||data+n>rom.size()||
               !rom_to_clone(rom,clone,src,dst,12u))return false;
            if(selected(sid)){
                const auto handle=kSamples+static_cast<std::uint32_t>(sid*4u);
                if(!store32(clone,handle,static_cast<std::uint32_t>(data))||
                   !store32(clone,dst+12u,handle))return false;
            }else if(!store32(clone,dst+12u,0u))return false;
        }
        // Exact pointer offsets read by the original func_8010655C; these are
        // synthetic isolated objects and DO NOT initialize the real engine.
        return store32(clone,E9_BIND_E84AB277D9A213FD1EB8,kDriver)&&
               store32(clone,kDriver+12u,kContext)&&
               store32(clone,kContext+32u,kTable)&&
               store32(clone,E9_BIND_A78C7B1E81A9843C0B96,static_cast<std::uint32_t>(kEntries))&&
               load32(clone.data(),E9_BIND_A78C7B1E81A9843C0B96,count)&&count==kEntries;
    }
public:
    bool run(const std::vector<std::uint8_t>& rom,const std::uint8_t* live,
             OriginalValidator validate){
        const int m=mode();
        if(m==0)return false;
        if(m<0){std::puts("[AudioStage29] BLOCKED unsupported mode (observe/replay only)");return false;}
        if(!live||!validate||rom.size()!=kRom||
           std::memcmp(rom.data()+kBankRom,"SN64",4)!=0||
           std::memcmp(rom.data()+kSseqRom,"SSEQ",4)!=0||
           be16(rom,kSseqRom+0x0eu)!=kEntries||
           be32(rom,kSseqRom+0x18u)!=kDescBytes){
            std::puts("[AudioStage29] BLOCKED ROM signature or original validator missing");return false;
        }
        std::uint32_t heap=0;
        if(!load32(live,E9_BIND_D903D524F599E52126EE,heap)||heap!=kHeap){
            std::puts("[AudioStage29] BLOCKED original audio heap mismatch");return false;
        }
        observe(live);
        if(m==1){std::puts("[AudioStage29] observe-only; original validator not executed");return true;}
        std::vector<std::uint8_t> clone(live,live+kRam);
        // Before scaffold: original game validator should reject the selected
        // IDs if the live manager is not yet initialized. Avoid calling it on
        // arbitrary host pointers: only test AFTER installing safe clone graph.
        if(!build_test_scaffold(rom,clone)){
            std::puts("[AudioStage29] BLOCKED detached registration scaffold validation");return false;
        }
        bool ok=true;
        for(const auto sid:kSelected){
            const auto result=validate(clone.data(),sid);
            std::printf("[AudioStage29 OriginalValidator] sid=%u result=%u expected=1\n",sid,result);
            ok = (result==1u)&&ok;
        }
        for(const std::uint32_t sid: {0u,172u,173u,0xFFFFFFFFu}){
            const auto result=validate(clone.data(),sid);
            std::printf("[AudioStage29 OriginalValidator] sid=%u result=%u expected=0\n",sid,result);
            ok=(result==0u)&&ok;
        }
        // Validate the count gate on a second copy where ONLY clone count=0;
        // this executes the authentic validator's early rejection branch.
        if(!store32(clone,E9_BIND_A78C7B1E81A9843C0B96,0u))ok=false;
        const auto zero=validate(clone.data(),159u);
        ok=(zero==0u)&&ok;
        std::printf("[AudioStage29 CountGate] sid=159 count=0 result=%u expected=0\n",zero);
        std::printf("[AudioStage29 Replay] clone_only=1 authentic_validator=%s "
                    "guest_registration=NOT_ATTEMPTED live_writes=NONE "
                    "guest_commit=LOCKED tick=LOCKED mixer=LOCKED\n",ok?"PASS":"FAIL");
        std::fflush(stdout);
        return ok;
    }
};
