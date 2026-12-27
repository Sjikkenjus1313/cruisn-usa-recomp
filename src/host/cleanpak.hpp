#include "bindings49.h"
#include <cstdint>
extern "C" bool diagnostics20();
extern "C" void capture20(bool);
#pragma once
// stage99v: reload, permit menu continuation, then scoped postrace transaction on disposable card.
#include "pak_guest.hpp"
#include "stage99v_mode.hpp"
#include "pak_create.hpp"
#include "stage99z6b_profile.hpp"
#include "stage99z6b1_checks.hpp"
#include "stage99z7b2a_checks.hpp"
#include "stage99z7b2b_checks.hpp"
#include "stage99z7b3_checks.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
namespace live99t {
static std::unique_ptr<pak99::Store> store;
static std::unique_ptr<pak99::Notes> notes;
static unsigned queries=0;
static unsigned capture_seq=0, results_seq=0;
static std::string capture_path(const char* path){return v99::continuous()?std::string(path)+"."+std::to_string(++capture_seq):std::string(path);}
static bool acked=false;
static unsigned read_pages=0;
static bool loaded=false, active=false, finished=false, changed=false, menu_returned=false;
static unsigned mask=0, spans=0, page_mask=0;
static pak99::Image before{}, candidate{};
static std::vector<unsigned> txpages;
static uint32_t company=0,game=0;
static constexpr uint32_t payload=E9_BIND_5CD4153F571777DE257D;
static int slot=-1;
static std::array<uint8_t,16> name{};static std::array<uint8_t,4> ext{};
[[noreturn]] inline void refuse(const char* why){std::fprintf(stderr,"[Stage99V Refuse] Controller Pak %s queries=%u ack=%d\n",why,queries,int(acked));std::fflush(stderr);std::abort();}
}
// Called only after the original nine-page creation and EEPROM readback.
// Keep the same locked Store alive. The original callback reloads both devices,
// so do not mark the continuous loader as already loaded or fake read counters.
extern "C" void stage99z6c_handoff(uint8_t* r){
 try{
  namespace old=live99m_v4;namespace now=live99t;
  pak99::require(v99::is(v99::Mode::create)&&std::getenv("CRUISN_STAGE99Z6B_FRESH")&&old::store&&old::notes&&old::creating&&old::creation_ack&&old::allocated&&old::written==9&&old::slot==0,"C creation state");
  pak99::require(!now::store&&!now::notes&&!now::loaded&&!now::active&&!now::acked&&!now::queries&&!now::read_pages,"C continuous state not pristine");
  pak99::require(pak99::guest_word(r,pak99::ram_size,E9_BIND_94784B65C46827A2132A)==2&&pak99::guest_word(r,pak99::ram_size,E9_BIND_193E459829088293E050)==0,"C device/index mismatch");
  constexpr size_t fresh_len=sizeof("Cruisn standalone Z6 fresh profile v1\n")-1;
  auto marker_bytes=z6b::read<fresh_len>(".stage99z6");pak99::require(std::equal(marker_bytes.begin(),marker_bytes.end(),z6b::fresh_marker),"C profile marker mismatch");
  pak99::require(z6b::inspect()==z6b::State::promote,"C incomplete disk pair");
  auto e=z6b::read<512>(z6b::eep);auto n=z6b::read<2304>(z6b::capture);z6b::check_pair(old::store->snapshot(),e,n);
  z6b::publish("stage99v/initial_eeprom.bin",e.data(),e.size(),false,"stage99v");
  // Durable promotion before returning into game code: a later failure can
  // safely restart from the initialized disk pair, without repeating creation.
  constexpr char marker[]="Cruisn standalone Z6 initialized profile v1\n";
  z6b::publish(".stage99z6",reinterpret_cast<const uint8_t*>(marker),sizeof(marker)-1,true,".");
  now::store=std::move(old::store);now::notes=std::move(old::notes);
  v99::promote_creation();
  std::puts("STAGE99Z6C_HANDOFF_PASS");std::fflush(stdout);
 }catch(const std::exception& e){live99t::refuse(e.what());}
}
extern "C" void stage99v_attach(uint8_t* r){using namespace live99t;
 if(v99::is(v99::Mode::create)){stage99v_empty_attach(r);return;}
 try{
 if(store)refuse("repeated attach");
 store=std::make_unique<pak99::Store>("stage99v/controller1.mpk");notes=std::make_unique<pak99::Notes>(*store);
 auto st=notes->stats();if(st.pages!=114||st.notes!=1)refuse("expected initialized diagnostic card");
 // Original device model: cartridge type=1, second 120-byte entry type=0, controller channel=0.
 // Only the HLE context prefix is initialized; low-level PFS remains guarded.
 for(unsigned i=0;i<120;i+=4)pak99::set32(r,E9_BIND_F2EFE12704EEB824EA1A+i,0);
 pak99::initialize_candidate(r,pak99::ram_size);
 pak99::set32(r,E9_BIND_193E459829088293E050,0xffffffffu);
 pak99::set32(r,E9_BIND_94784B65C46827A2132A,2);
 std::printf("[Stage99V Device] count=2 game_pak=1 controller_pak=1 channel=0 pages=%u notes=%u\n",st.pages,st.notes);std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
static void stage99v_query(uint8_t* r,recomp_context* c,uint32_t pc){using namespace live99t;
 if(v99::is(v99::Mode::create)){stage99v_empty_query(r,c,pc);return;}
 try{
 if(v99::continuous()&&pc==E9_BIND_152F19C024392873C632&&acked&&!active){queries=0;read_pages=0;acked=false;loaded=false;}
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
 if(uint32_t(c->r2)!=0)refuse("unexpected query result");
 if(pc==E9_BIND_9B722064659408AB962F){
  uint32_t out=pak99::guest_word(r,pak99::ram_size,uint32_t(c->r29)+20);
  slot=int32_t(pak99::guest_word(r,pak99::ram_size,out));
  if(slot!=0||pak99::chain(store->snapshot(),slot).size()!=9)refuse("unexpected note slot/chain");
 }
 ++queries;
 std::printf("[Stage99V PakQuery] pc=%08x result=%u sequence=%u\n",pc,(unsigned)c->r2,queries);std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
static void stage99v_read_page(uint8_t* r,recomp_context* c){using namespace live99t;
 if(v99::is(v99::Mode::create)){stage99v_write_page(r,c);return;}
 try{
 uint32_t sp=c->r29;
 if(!notes||queries!=3||acked||read_pages>=9||!pak99::range(sp,24)||uint32_t(c->r4)!=pak99::pfs_context||uint32_t(c->r5)!=uint32_t(slot)||uint32_t(c->r6)!=0||uint32_t(c->r7)!=read_pages*256||pak99::guest_word(r,pak99::ram_size,sp+16)!=256||pak99::guest_word(r,pak99::ram_size,sp+20)!=payload+read_pages*256)refuse("page read ABI (writes prohibited)");
 pak99::GuestNotes guest(*notes);guest.call(E9_BIND_02DB66382E74A820F2CA,r,pak99::ram_size,*c);if(c->r2!=0)refuse("page read failed");
 ++read_pages;std::printf("[Stage99V PageRead] n=%u offset=%u bytes=256\n",read_pages,(read_pages-1)*256);std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" bool stage99v_card_ack(uint8_t* r){using namespace live99t;
 if(v99::is(v99::Mode::create))return stage99v_empty_card_ack();
 if(acked)return false;
 try{
 if(queries!=3||read_pages!=9||slot!=0||pak99::guest_word(r,pak99::ram_size,E9_BIND_193E459829088293E050)!=uint32_t(slot))refuse("original loader did not accept note");
 auto x=store->snapshot();auto pages=pak99::chain(x,slot);
 if(pages.size()!=9)refuse("chain size");
 for(unsigned i=0;i<2304;++i)if(x[pages[i/256]*256+i%256]!=pak99::get8(r,payload+i))refuse("payload compare");
 acked=true;std::puts("[Stage99V ReadAck] all 2304 bytes match disk; original note index installed");std::fflush(stdout);return true;
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" void stage99v_reload_done(uint8_t* r,recomp_context* c){using namespace live99t;
 if(loaded||!acked||read_pages!=9||uint32_t(c->r4)!=1||uint32_t(c->r5)!=0||uint32_t(c->r25)!=E9_BIND_61BA96152CBBB9D8658E)refuse("original success callback");
 if(!v99::continuous() || diagnostics20() || v99::creation_promoted.load(std::memory_order_acquire)){ try{std::array<uint8_t,2304> b{};for(unsigned i=0;i<b.size();++i)b[i]=pak99::get8(r,payload+i);z6b::publish(capture_path("stage99v/reloaded_note.bin").c_str(),b.data(),b.size(),false,"stage99v");}catch(const std::exception& e){refuse(e.what());}}else{++capture_seq;}
 loaded=true;std::puts("STAGE99V_LIVE_NOTE_RELOAD_PASS");
 if(v99::creation_promoted.load(std::memory_order_acquire)&&!menu_returned)std::puts("STAGE99Z6C_SAME_PROCESS_RELOAD_PASS");std::fflush(stdout);
}

// The original slot wrapper supplies the device mask. Buffer writes until its
// exact final worker acknowledgement, then commit a complete validated image.
extern "C" void stage99v_tx_begin(unsigned bits){using namespace live99t;
 try{if(!loaded||active||bits>3)refuse("slot update begin");
 before=store->snapshot();candidate=before;txpages=pak99::chain(before,slot);
 if(txpages.size()!=9)refuse("invalid transaction note chain");
 active=true;finished=false;changed=false;mask=bits;spans=0;page_mask=0;
 }catch(const std::exception& e){refuse(e.what());}
}
static void stage99v_write_span(uint8_t* r,recomp_context* c){using namespace live99t;
 try{uint32_t sp=c->r29,off=c->r7;
 if(!active||finished||!(mask&2)||!pak99::range(sp,24)||(sp&3)||uint32_t(c->r4)!=pak99::pfs_context||uint32_t(c->r5)!=uint32_t(slot)||uint32_t(c->r6)!=1)refuse("slot write ABI");
 unsigned len=pak99::guest_word(r,pak99::ram_size,sp+16),addr=pak99::guest_word(r,pak99::ram_size,sp+20);
 if(!len||off%256||len%256||uint64_t(off)+len>2304||addr!=payload+off)refuse("slot write range");
 unsigned bits=((1u<<(len/256))-1u)<<(off/256);if(page_mask&bits)refuse("duplicate slot write pages");
 for(unsigned i=0;i<len;++i){unsigned pos=off+i;candidate[txpages[pos/256]*256+pos%256]=pak99::get8(r,addr+i);}
 ++spans;page_mask|=bits;c->r2=0;
 std::printf("[Stage99V WriteSpan] offset=%u bytes=%u page_mask=%03x\n",off,len,page_mask);std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
namespace live99t {
static bool copy_started=false;
static std::array<uint8_t,2304> copy_source{},copy_expected{};
static std::array<uint8_t,512> source_eep{};
static pak99::Image copy_card{};
static uint8_t left=0,right=0;
static constexpr uint32_t cart=E9_BIND_1E1B685692D80F20DCE6;
static std::array<uint8_t,512> read_eep(){
 auto b=z6b::read<512>(z6b::eep);return b;
}
static unsigned cart_offset(unsigned i){return i<16?i:i<32?0x6f0+i-16:0x720+i-32;}
}
namespace live99t {
static unsigned b1_scope=0;
static z6b::Eep b1_eep{};
static pak99::Image b1_card{};
static z6b::Eep b1_guest_eep(uint8_t* r){z6b::Eep x{};for(unsigned i=0;i<x.size();++i)x[i]=pak99::get8(r,cart+cart_offset(i));return x;}
static z6b::Note b1_note(const pak99::Image& x){z6b::Note n{};auto pages=pak99::chain(x,slot);pak99::require(pages.size()==9,"B1 note chain");for(unsigned i=0;i<n.size();++i)n[i]=x[pages[i/256]*256+i%256];return n;}
static z6b::Note b1_guest_note(uint8_t* r){z6b::Note n{};for(unsigned i=0;i<n.size();++i)n[i]=pak99::get8(r,payload+i);return n;}
static void b1_verify(uint8_t* r,unsigned scope,unsigned bits){
 auto e=b1_guest_eep(r);auto n=b1_guest_note(r);
 pak99::require(scope>=27?z7b3::allowed(scope,bits,b1_eep,e,b1_note(b1_card),n):scope>=15?z7b2b::allowed(scope,bits,b1_eep,e,b1_note(b1_card),n):scope>=3?z7b2a::allowed(scope,bits,b1_eep,e,b1_note(b1_card),n):b1::allowed(scope,b1_eep,e,b1_note(b1_card),n),"B1 unexpected career/occupancy mutation");
 if(!(bits&1))pak99::require(read_eep()==b1_eep,"B1 unexpected EEPROM write");
 if(!(bits&2))pak99::require(store->snapshot()==b1_card,"B1 unexpected card write");
}
}
extern "C" void stage99z6b1_prepare(uint8_t* r,unsigned scope,unsigned bits){using namespace live99t;
 try{if(active||b1_scope||!loaded||!store)refuse("B1 prepare state");b1_eep=read_eep();b1_card=store->snapshot();z6b::check_eep(b1_eep);z6b::check_note(b1_note(b1_card));b1_verify(r,scope,bits);b1_scope=scope;}
 catch(const std::exception& e){refuse(e.what());}
}
extern "C" bool same21(){
 using namespace live99t;
 return active && !finished && mask==3 && menu_returned && b1_scope==2 && !copy_started &&
        v99::continuous() && !diagnostics20() && !v99::creation_promoted.load(std::memory_order_acquire);
}
extern "C" void stage99v_tx_ack(uint8_t* r,unsigned bits){using namespace live99t;
 try{if(!active||finished||bits!=mask)refuse("slot ack state");
 if(b1_scope)b1_verify(r,b1_scope,bits);
 if(mask&1){
  auto disk=z6b::read<512>(z6b::eep);
  for(unsigned i=0;i<512;++i){unsigned addr=i<16?E9_BIND_1E1B685692D80F20DCE6+i:i<32?E9_BIND_99B42870C92D69C7423A+i-16:E9_BIND_CB4926F3C9D6697D8111+i-32;if(disk[i]!=pak99::get8(r,addr))refuse("EEPROM disk/guest mismatch");}
  std::puts("[Stage99V EEPROMVerify] all 512 bytes match original guest regions");std::fflush(stdout);
 }
 if(mask&2){
  std::array<uint8_t,2304> note{};for(unsigned i=0;i<note.size();++i){note[i]=candidate[txpages[i/256]*256+i%256];if(note[i]!=pak99::get8(r,payload+i))refuse("slot full payload mismatch");}
  for(unsigned i=0;i<12;++i)if(note[i]!=before[txpages[0]*256+i])refuse("slot signature changed");
  if(note[1776]!=3)refuse("slot version");
  for(unsigned j=0;j<4;++j){unsigned sum=0;for(unsigned i=19-j;i<2304;i+=4)sum+=note[i];if(note[12+j]!=(sum&255))refuse("slot checksum");}
  if(v99::copy_mask()==2){
   if(!copy_started||mask!=2||note!=copy_expected||before!=copy_card||read_eep()!=source_eep)refuse("copy precommit exact payload/source check");
   for(unsigned i=0;i<2304;++i)if(pak99::get8(r,cart+i)!=copy_source[i])refuse("source RAM changed before commit");
  }else if(!v99::is(v99::Mode::race)&&!v99::continuous())refuse("card write prohibited in this profile");
  pak99::validate(candidate);changed=candidate!=before;if(changed&&!spans)refuse("changed without original write");
  if(changed){
   if(store->edit([&](pak99::Image& x){if(x!=before)refuse("card changed during transaction");x=candidate;return 0;})!=0||store->snapshot()!=candidate)refuse("card commit");
   // Persist original RAM bytes independently for launcher verification.
   const char* path=menu_returned?"stage99v/race_note.bin":"stage99v/menu_note.bin";
   
   std::array<uint8_t,2304> guest{};for(unsigned i=0;i<guest.size();++i)guest[i]=pak99::get8(r,payload+i);
   if(!same21()){
    z6b::publish(capture_path(path).c_str(),guest.data(),guest.size(),false,"stage99v");
   }else{++capture_seq;}
  }
  std::printf("[Stage99V CardCommit] spans=%u page_mask=%03x changed=%d exact_guest_match=1\n",spans,page_mask,int(changed));std::fflush(stdout);
 }else if(spans||candidate!=before)refuse("unexpected card write");
 if(b1_scope){z6b::check_eep(read_eep());z6b::check_note(b1_note(store->snapshot()));if(b1_scope>=27){std::printf("[Stage99Z7B3 Verified] scope=%u mask=%u\n",b1_scope,bits);std::fflush(stdout);}else if(b1_scope>=15){std::printf("[Stage99Z7B2B Verified] scope=%u mask=%u\n",b1_scope,bits);std::fflush(stdout);}else if(b1_scope>=3){std::printf("[Stage99Z7B2A Verified] scope=%u mask=%u\n",b1_scope,bits);std::fflush(stdout);}std::printf("[Stage99Z6B1 StorageVerified] scope=%u mask=%u\n",b1_scope,bits);std::fflush(stdout);}
 finished=true;
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" void stage99v_tx_done(unsigned callback){using namespace live99t;
 if(!active||!finished)refuse("slot transaction not acknowledged");active=false;
 const bool deletion=b1_scope>=27&&b1_scope<39;
 if(deletion&&callback!=E9_BIND_2581D5349D4FDA6EA0FB)refuse("wrong delete callback");
 if(b1_scope){if(b1_scope>=27){std::printf("[Stage99Z7B3 Return] scope=%u mask=%u callback=%08x\n",b1_scope,mask,callback);std::fflush(stdout);}else if(b1_scope>=15){std::printf("[Stage99Z7B2B Return] scope=%u mask=%u callback=%08x\n",b1_scope,mask,callback);std::fflush(stdout);}else if(b1_scope>=3){std::printf("[Stage99Z7B2A Return] scope=%u mask=%u callback=%08x\n",b1_scope,mask,callback);std::fflush(stdout);}std::printf("[Stage99Z6B1 OriginalReturn] scope=%u mask=%u callback=%08x\n",b1_scope,mask,callback);std::fflush(stdout);b1_scope=0;}
 if(deletion){std::puts("STAGE99Z7B3_ORIGINAL_DELETE_PASS");std::fflush(stdout);return;}
 if(callback==E9_BIND_FB882F26E6FAC70A516B){std::puts("[Stage99V CopyReturn] original storage callback returned");std::fflush(stdout);return;}
 if(callback==E9_BIND_84B246E5501D25835F94){if(menu_returned&&!v99::continuous())refuse("repeat slot transaction");menu_returned=true;std::puts("STAGE99V_MENU_CONTINUATION_PASS");std::fflush(stdout);return;}
 if((callback!=0&&callback!=E9_BIND_1D19BA38EBDFC108F7BA)||!menu_returned)refuse("unexpected race completion");
 if(v99::continuous()&&callback==E9_BIND_1D19BA38EBDFC108F7BA){std::printf("[Stage99W ResultsReturn] n=%u changed=%d mask=%u\n",++results_seq,int(changed),mask);std::fflush(stdout);}
 if(changed){unsigned slot_changes=0;for(unsigned i=0x720;i<0x770;++i)slot_changes+=candidate[txpages[i/256]*256+i%256]!=before[txpages[i/256]*256+i%256];std::printf("[Stage99V SelectedSlotDelta] bytes=%u\n",slot_changes);std::printf("[Stage99V RaceReturn] continuation=%08x\n",callback);std::puts("STAGE99V_LIVE_RACE_CARD_UPDATE_PASS");std::fflush(stdout);if(!v99::continuous())std::exit(0);}
}


extern "C" void stage99v_to_card_before(uint8_t* r){using namespace live99t;
 try{
 if(!loaded||active||copy_started||pak99::guest_word(r,pak99::ram_size,E9_BIND_99360653FCC364890303)!=0||pak99::guest_word(r,pak99::ram_size,E9_BIND_E9289C1C1235303E7789)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_00A328288C594D834AD5)!=1)refuse("copy requires GAME PAK source and YES");
 copy_card=store->snapshot();auto pages=pak99::chain(copy_card,slot);if(pages.size()!=9)refuse("copy chain");
 source_eep=read_eep();
 for(unsigned i=0;i<2304;++i){copy_source[i]=pak99::get8(r,cart+i);if(pak99::get8(r,payload+i)!=copy_card[pages[i/256]*256+i%256])refuse("destination changed before copy");}
 for(unsigned i=0;i<512;++i)if(source_eep[i]!=copy_source[cart_offset(i)])refuse("source EEPROM/guest mismatch");
 if(copy_source[1776]!=3)refuse("source version");
 for(unsigned i=0;i<12;++i)if(copy_source[i]!=copy_card[pages[0]*256+i])refuse("source signature");
 copy_expected=copy_source;
 for(unsigned j=0;j<4;++j){unsigned sum=0;for(unsigned i=0x723-j;i<2304;i+=4)sum+=copy_source[i];if(copy_source[12+j]!=(sum&255))refuse("source checksum");sum=0;for(unsigned i=19-j;i<2304;i+=4)sum+=copy_source[i];copy_expected[12+j]=uint8_t(sum);}
 bool differs=false;for(unsigned i=0;i<2304;++i)differs|=copy_expected[i]!=copy_card[pages[i/256]*256+i%256];if(!differs&&!v99::continuous())refuse("source and destination identical");
 z6b::publish(capture_path("stage99v/source_note.bin").c_str(),copy_source.data(),copy_source.size(),false,"stage99v");
 left=pak99::get8(r,cart-1);right=pak99::get8(r,payload+2304);copy_started=true;
 std::puts("[Stage99V CopyBegin] source=0 destination=1 exact_EEPROM_projection=1");std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" void stage99v_to_card_compare(uint8_t* r,recomp_context* c){using namespace live99t;
 if(!copy_started||uint32_t(c->r4)!=E9_BIND_FB882F26E6FAC70A516B||uint32_t(c->r5)!=2)refuse("wrong copy destination/continuation");
 for(unsigned i=0;i<2304;++i)if(pak99::get8(r,payload+i)!=copy_source[i]||pak99::get8(r,cart+i)!=copy_source[i])refuse("original copy loop mismatch");
 if(left!=pak99::get8(r,cart-1)||right!=pak99::get8(r,payload+2304))refuse("copy adjacent memory changed");
 std::puts("STAGE99V_LIVE_GUEST_COPY_PASS");std::fflush(stdout);
}
extern "C" void stage99v_to_card_finish(uint8_t* r){using namespace live99t;
 try{
 if(!copy_started||active||!finished||(!changed&&!v99::continuous())||mask!=2||read_eep()!=source_eep||pak99::guest_word(r,pak99::ram_size,E9_BIND_949B1965F012AA122780)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_99360653FCC364890303)!=2)refuse("copy completion state");
 auto expected_image=copy_card;auto pages=pak99::chain(copy_card,slot);unsigned delta=0;
 for(unsigned i=0;i<2304;++i){if(pak99::get8(r,cart+i)!=copy_source[i])refuse("copy source RAM changed");if(pak99::get8(r,payload+i)!=copy_expected[i])refuse("copy destination RAM mismatch");expected_image[pages[i/256]*256+i%256]=copy_expected[i];delta+=copy_expected[i]!=copy_source[i];}
 if(store->snapshot()!=expected_image)refuse("copy disk image mismatch");
 std::printf("[Stage99V CopyChecksum] source=%02x%02x%02x%02x destination=%02x%02x%02x%02x changed_bytes=%u exact_destination=1\n",copy_source[12],copy_source[13],copy_source[14],copy_source[15],copy_expected[12],copy_expected[13],copy_expected[14],copy_expected[15],delta);
 std::puts("STAGE99V_DESTINATION_CHECKSUM_PASS\nSTAGE99V_LIVE_COPY_TO_CONTROLLER_PAK_PASS");std::fflush(stdout);if(!v99::continuous())std::exit(0);copy_started=false;v99::current_copy_mask=0;
 }catch(const std::exception& e){refuse(e.what());}
}

extern "C" void stage99v_to_game_before(uint8_t* r){using namespace live99t;
 try{
 if(!loaded||active||copy_started||pak99::guest_word(r,pak99::ram_size,E9_BIND_99360653FCC364890303)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_E9289C1C1235303E7789)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_00A328288C594D834AD5)!=1)refuse("copy requires PAK 1 source and YES");
 copy_card=store->snapshot();auto pages=pak99::chain(copy_card,slot);if(pages.size()!=9)refuse("copy chain");
 for(unsigned i=0;i<2304;++i){copy_source[i]=pak99::get8(r,payload+i);if(copy_source[i]!=copy_card[pages[i/256]*256+i%256])refuse("copy source differs from saved note");}
 left=pak99::get8(r,E9_BIND_54ACC92AE727038E9AA6);right=pak99::get8(r,payload+2304);copy_started=true;
 std::puts("[Stage99V CopyBegin] source=1 destination=0 exact_disk_source=1");std::fflush(stdout);
 }catch(const std::exception& e){refuse(e.what());}
}
extern "C" void stage99v_to_game_compare(uint8_t* r,recomp_context* c){using namespace live99t;
 if(!copy_started||uint32_t(c->r4)!=E9_BIND_FB882F26E6FAC70A516B||uint32_t(c->r5)!=1)refuse("wrong copy destination/continuation");
 for(unsigned i=0;i<2304;++i)if(pak99::get8(r,payload+i)!=copy_source[i]||pak99::get8(r,E9_BIND_1E1B685692D80F20DCE6+i)!=copy_source[i])refuse("original copy loop mismatch");
 if(left!=pak99::get8(r,E9_BIND_54ACC92AE727038E9AA6)||right!=pak99::get8(r,payload+2304))refuse("copy adjacent memory changed");
 std::puts("STAGE99V_LIVE_GUEST_COPY_PASS");std::fflush(stdout);
}
extern "C" void stage99v_to_game_finish(uint8_t* r){using namespace live99t;
 try{
 if(!copy_started||active||!finished||mask!=1||store->snapshot()!=copy_card||pak99::guest_word(r,pak99::ram_size,E9_BIND_949B1965F012AA122780)!=1||pak99::guest_word(r,pak99::ram_size,E9_BIND_99360653FCC364890303)!=2)refuse("copy completion state");
 // The original worker 8003A84C stores the destination-specific checksum
 // returned by 8003AAB8 at +0x0c before writing EEPROM. The cartridge
 // checksum covers only +0x720..+0x8ff; the card checksum covers +0x10..+0x8ff.
 auto expected=copy_source;
 for(unsigned j=0;j<4;++j){unsigned sum=0;for(unsigned i=0x723-j;i<2304;i+=4)sum+=copy_source[i];expected[12+j]=uint8_t(sum);}
 unsigned checksum_delta=0;
 for(unsigned i=0;i<2304;++i){
  if(pak99::get8(r,payload+i)!=copy_source[i]){std::fprintf(stderr,"[Stage99V CopyMismatch] source offset=%03x\n",i);refuse("copy source RAM changed");}
  if(pak99::get8(r,E9_BIND_1E1B685692D80F20DCE6+i)!=expected[i]){std::fprintf(stderr,"[Stage99V CopyMismatch] destination offset=%03x actual=%02x expected=%02x\n",i,pak99::get8(r,E9_BIND_1E1B685692D80F20DCE6+i),expected[i]);refuse("copy destination RAM mismatch");}
  checksum_delta+=expected[i]!=copy_source[i];
 }
 std::printf("[Stage99V CopyChecksum] source=%02x%02x%02x%02x destination=%02x%02x%02x%02x changed_bytes=%u exact_destination=1\n",copy_source[12],copy_source[13],copy_source[14],copy_source[15],expected[12],expected[13],expected[14],expected[15],checksum_delta);std::fflush(stdout);
 std::puts("STAGE99V_DESTINATION_CHECKSUM_PASS");
 auto disk=z6b::read<512>(z6b::eep);
 for(unsigned i=0;i<512;++i){unsigned k=i<16?i:i<32?0x6f0+i-16:0x720+i-32;if(disk[i]!=expected[k])refuse("copy EEPROM projection mismatch");}
 std::puts("STAGE99V_LIVE_COPY_TO_GAME_PAK_PASS");std::fflush(stdout);if(!v99::continuous())std::exit(0);copy_started=false;v99::current_copy_mask=0;
 }catch(const std::exception& e){refuse(e.what());}
}

extern "C" void stage99v_copy_before(uint8_t* r){if(v99::continuous()){if(v99::current_copy_mask||live99t::copy_started)live99t::refuse("nested copy");unsigned source=pak99::guest_word(r,pak99::ram_size,E9_BIND_99360653FCC364890303);if(source>1)live99t::refuse("copy source");v99::current_copy_mask=source==1?1:2;}if(v99::copy_mask()==1)stage99v_to_game_before(r);else if(v99::copy_mask()==2)stage99v_to_card_before(r);else live99t::refuse("copy outside selected profile");}
extern "C" void stage99v_copy_compare(uint8_t* r,recomp_context* c){if(v99::copy_mask()==1)stage99v_to_game_compare(r,c);else if(v99::copy_mask()==2)stage99v_to_card_compare(r,c);else live99t::refuse("copy outside selected profile");}
extern "C" void stage99v_copy_finish(uint8_t* r){if(v99::copy_mask()==1)stage99v_to_game_finish(r);else if(v99::copy_mask()==2)stage99v_to_card_finish(r);else live99t::refuse("copy outside selected profile");}
