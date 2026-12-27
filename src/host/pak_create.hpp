#include "bindings49.h"
#pragma once
// stage99v: scoped creation transaction on diagnostic card only.
#include "pak_guest.hpp"
#include "stage99z6b_profile.hpp"
extern "C" void stage99z4_audio_close();
extern "C" void stage99z6c_handoff(uint8_t*);
#include <cstdio>
#include <cstdlib>
#include <memory>
namespace live99m_v4 {
static std::unique_ptr<pak99::Store> store;
static std::unique_ptr<pak99::Notes> notes;
static unsigned queries=0;
static bool acked=false, decision=false, creating=false, allocated=false, creation_ack=false;
static unsigned written=0;
static uint32_t company=0,game=0;
static constexpr uint32_t payload=E9_BIND_5CD4153F571777DE257D;
static int slot=-1;
static std::array<uint8_t,16> name{};static std::array<uint8_t,4> ext{};
[[noreturn]] inline void refuse(const char* why){std::fprintf(stderr,"[Stage99V Refuse] Controller Pak %s queries=%u ack=%d\n",why,queries,int(acked));std::fflush(stderr);std::abort();}
}
extern "C" void stage99v_empty_attach(uint8_t* r){using namespace live99m_v4;
 try{
 if(store)refuse("repeated attach");
 store=std::make_unique<pak99::Store>("stage99v/controller1.mpk");notes=std::make_unique<pak99::Notes>(*store);
 auto st=notes->stats();if(st.pages!=123||st.notes!=0)refuse("expected empty diagnostic card");
 // Original device model: cartridge type=1, second 120-byte entry type=0, controller channel=0.
 // Only the HLE context prefix is initialized; low-level PFS remains guarded.
 for(unsigned i=0;i<120;i+=4)pak99::set32(r,E9_BIND_F2EFE12704EEB824EA1A+i,0);
 pak99::initialize_candidate(r,pak99::ram_size);
 pak99::set32(r,E9_BIND_193E459829088293E050,0xffffffffu);
 pak99::set32(r,E9_BIND_94784B65C46827A2132A,2);
 std::printf("[Stage99V Device] count=2 game_pak=1 controller_pak=1 channel=0 pages=%u notes=%u\n",st.pages,st.notes);std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
static void stage99v_empty_query(uint8_t* r,recomp_context* c,uint32_t pc){using namespace live99m_v4;
 try{
 if(!notes||acked||uint32_t(c->r4)!=pak99::pfs_context)refuse("wrong query context");
 unsigned expected=queries==0?E9_BIND_152F19C024392873C632:queries==1?E9_BIND_F48376E2724401EC814E:queries==2?E9_BIND_9B722064659408AB962F:0;
 if(pc!=expected)refuse("query order");
 if(pc==E9_BIND_9B722064659408AB962F && (uint32_t(c->r5)==0||uint32_t(c->r6)==0||uint32_t(c->r7)!=E9_BIND_93BBC542D21518F90AA7))refuse("unexpected game identity");
 if(pc==E9_BIND_9B722064659408AB962F){
 company=uint32_t(c->r5);game=uint32_t(c->r6);
 if(pak99::guest_word(r,pak99::ram_size,uint32_t(c->r29)+16)!=E9_BIND_5B4983288BFB721120AF)refuse("extension pointer");
 for(unsigned i=0;i<16;++i)name[i]=pak99::get8(r,E9_BIND_93BBC542D21518F90AA7+i);
 for(unsigned i=0;i<4;++i)ext[i]=pak99::get8(r,E9_BIND_5B4983288BFB721120AF+i);
 }
 pak99::GuestNotes guest(*notes);guest.call(pc,r,pak99::ram_size,*c);
 if(uint32_t(c->r2)!=(pc==E9_BIND_9B722064659408AB962F?5u:0u))refuse("unexpected query result");
 ++queries;
 std::printf("[Stage99V PakQuery] pc=%08x result=%u sequence=%u\n",pc,(unsigned)c->r2,queries);std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" bool stage99v_empty_card_ack(){using namespace live99m_v4;if(queries!=3||acked)return false;acked=true;std::puts("[Stage99V PakAck] all three original read-only queries completed");std::fflush(stdout);return true;}
extern "C" void stage99v_empty_decision(uint8_t* r,recomp_context* c){using namespace live99m_v4;
 if(!acked||queries!=3||uint32_t(c->r4)!=1||uint32_t(c->r5)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_94784B65C46827A2132A)!=2)refuse("unexpected original callback");
 std::puts("[Stage99V EmptyDecision] original loader selected device=1 reason=1 (note absent, capacity available)");
 std::puts("STAGE99V_LIVE_EMPTY_CARD_DISCOVERY_PASS");std::fflush(stdout);
 decision=true; // continue original dialog and wait for user START
}

extern "C" void stage99v_create_begin(uint8_t* r,recomp_context* c){using namespace live99m_v4;
 if(!decision||creating||allocated||uint32_t(c->r4)!=1||uint32_t(c->r5)!=E9_BIND_E5A1DBCAA1A71EF53A51||pak99::guest_word(r,pak99::ram_size,E9_BIND_91D5270E20FB4424EC71)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_2D3A680FC1DD2AA4B836)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_5E02368E400A736B2DE7)!=E9_BIND_FBB182CCB75D1509FEDF||pak99::guest_word(r,pak99::ram_size,E9_BIND_94784B65C46827A2132A)!=2)refuse("creation entry contract");
 creating=true;std::puts("[Stage99V CreateEnter] original START confirmation");std::fflush(stdout);
}
static void stage99v_allocate(uint8_t* r,recomp_context* c){using namespace live99m_v4;
 try{
 uint32_t sp=c->r29;
 if(!creating||allocated||!pak99::range(sp,28)||uint32_t(c->r4)!=pak99::pfs_context||uint32_t(c->r5)!=company||uint32_t(c->r6)!=game||uint32_t(c->r7)!=E9_BIND_93BBC542D21518F90AA7||pak99::guest_word(r,pak99::ram_size,sp+16)!=E9_BIND_5B4983288BFB721120AF||pak99::guest_word(r,pak99::ram_size,sp+20)!=2304||pak99::guest_word(r,pak99::ram_size,sp+24)!=sp+0x44)refuse("allocation ABI");
 for(unsigned i=0;i<16;++i)if(name[i]!=pak99::get8(r,E9_BIND_93BBC542D21518F90AA7+i))refuse("name changed");
 for(unsigned i=0;i<4;++i)if(ext[i]!=pak99::get8(r,E9_BIND_5B4983288BFB721120AF+i))refuse("extension changed");
 pak99::GuestNotes guest(*notes);guest.call(E9_BIND_0392CC7542F34004D5FE,r,pak99::ram_size,*c);slot=int32_t(pak99::guest_word(r,pak99::ram_size,sp+0x44));
 if(c->r2!=0||slot!=0||notes->stats().notes!=1||notes->stats().pages!=114)refuse("allocation failed");
 allocated=true;std::puts("[Stage99V Allocated] note=0 pages=9 bytes=2304");std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
static void stage99v_write_page(uint8_t* r,recomp_context* c){using namespace live99m_v4;
 try{
 uint32_t sp=c->r29;
 if(!creating||!allocated||creation_ack||written>=9||!pak99::range(sp,24)||uint32_t(c->r4)!=pak99::pfs_context||uint32_t(c->r5)!=uint32_t(slot)||uint32_t(c->r6)!=1||uint32_t(c->r7)!=written*256||pak99::guest_word(r,pak99::ram_size,sp+16)!=256||pak99::guest_word(r,pak99::ram_size,sp+20)!=payload+written*256)refuse("page write ABI");
 pak99::GuestNotes guest(*notes);guest.call(E9_BIND_02DB66382E74A820F2CA,r,pak99::ram_size,*c);if(c->r2!=0)refuse("page write failed");
 ++written;std::printf("[Stage99V PageWrite] n=%u offset=%u bytes=256\n",written,(written-1)*256);std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" bool stage99v_create_ack(uint8_t* r){using namespace live99m_v4;
 if(!creating||creation_ack)return false;
 try{
 if(!allocated||written!=9||pak99::guest_word(r,pak99::ram_size,E9_BIND_193E459829088293E050)!=uint32_t(slot))refuse("incomplete creation");
 auto x=store->snapshot();auto pages=pak99::chain(x,slot);if(pages.size()!=9)refuse("chain size");
 uint32_t sig=pak99::guest_word(r,pak99::ram_size,E9_BIND_13635518DBFEC4B09CEB);if(!pak99::range(sig,12))refuse("signature pointer");
 for(unsigned i=0;i<12;++i)if(pak99::get8(r,sig+i)!=pak99::get8(r,payload+i))refuse("payload signature");
 for(unsigned i=0;i<2304;++i)if(x[pages[i/256]*256+i%256]!=pak99::get8(r,payload+i))refuse("payload compare");
 creation_ack=true;std::puts("[Stage99V CreateAck] exact original 2304-byte payload committed");std::fflush(stdout);return true;
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" void stage99v_create_done(uint8_t* r,recomp_context* c){using namespace live99m_v4;
 if(!creating||!creation_ack||written!=9||uint32_t(c->r4)!=1||uint32_t(c->r25)!=E9_BIND_E5A1DBCAA1A71EF53A51)refuse("original completion callback");
 const bool fresh=std::getenv("CRUISN_STAGE99Z6B_FRESH")!=nullptr;
 if(fresh){try{
 z6b::Note note{};for(unsigned i=0;i<note.size();++i)note[i]=pak99::get8(r,payload+i);
 auto e=z6b::read<512>(z6b::eep);z6b::check_pair(store->snapshot(),e,note);
 for(unsigned i=0;i<512;++i){unsigned off=i<16?i:i<32?0x6f0+i-16:0x720+i-32;if(e[i]!=pak99::get8(r,E9_BIND_1E1B685692D80F20DCE6+off))refuse("fresh EEPROM guest compare");}
 std::puts("[Stage99Z6B InitialEEPROM] original 512-byte payload verified");std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}}
 // Persist a local reference of the exact guest bytes for independent disk comparison.
 try{std::array<uint8_t,2304> b{};for(unsigned i=0;i<b.size();++i)b[i]=pak99::get8(r,payload+i);z6b::publish("stage99v/guest_note.bin",b.data(),b.size(),false,"stage99v");}catch(const std::exception& e){refuse(e.what());}
 std::puts("STAGE99V_LIVE_NOTE_CREATION_PASS");std::fflush(stdout);
 if(fresh){
 stage99z6c_handoff(r);std::puts("STAGE99Z6B_FRESH_CREATION_PASS");std::puts("[Stage99Z6C] returning to original callback 8003faa0; no process restart");std::fflush(stdout);return;}
 std::exit(0);
}
