#include "recomp.h"
#include "funcs.h"























extern void stage99v_race_call(uint8_t*,recomp_context*);






#include <cstdio>
#include <cstdlib>
extern "C" bool stage92b_armed();
extern "C" void stage99v_reset_reads();
extern "C" bool stage99v_reads_complete();
#include "stage99v_mode.hpp"
extern "C" bool stage99v_card_ack(uint8_t*);
static bool stage99v_menu_pending=false;
static unsigned stage99v_menu_device=0;
static uint8_t* stage99v_menu_ram=nullptr;
extern "C" bool stage99v_consume_sync(){
    if(!stage99v_menu_pending)return false;
    if(stage99v_menu_device==0 ? !stage99v_reads_complete() : !stage99v_card_ack(stage99v_menu_ram))return false;
    stage99v_menu_pending=false;return true;
}



static void stage99z7b3_delete_call(uint8_t*,recomp_context*,unsigned,unsigned,unsigned);



#include "slot_format.hpp"













extern "C" void stage99v_create_begin(uint8_t*,recomp_context*);



                                                                      
extern "C" bool stage92b_armed();
extern "C" void stage99v_tx_begin(unsigned);
extern "C" void stage99v_tx_ack(uint8_t*,unsigned);
extern "C" void stage99v_tx_done(unsigned);
extern "C" void stage99z6b1_prepare(uint8_t*,unsigned,unsigned);
namespace slot_sync99 {
struct State { bool active=false, consumed=false; uint32_t mask=0, callback=0; uint64_t writes=0; bool final_tour=false; };
static thread_local State state;
static thread_local bool race_call=false;
static thread_local bool results_call=false;
                                                                            
static thread_local unsigned menu_save_site=0;
static thread_local bool copy_call=false;
static thread_local bool delete_call=false;
static thread_local unsigned delete_dev=0,delete_idx=0,delete_player=0;
[[noreturn]] static void refuse(const char* why){
 std::fprintf(stderr,"[Stage99V Refuse] slot sync %s mask=%u writes=%016llx consumed=%d\n",why,state.mask,(unsigned long long)state.writes,(int)state.consumed);std::fflush(stderr);std::abort();
}
static bool enter(uint8_t* rdram,recomp_context* ctx){
 auto& s=state;
 uint32_t cb=(uint32_t)MEM_W(0,0x8014c6c0u),overlay=(uint32_t)MEM_W(0,0x8014c6ccu);
 const bool results=results_call;
 const bool postrace=race_call||results;
 const bool null_results=v99::continuous() && results && (menu_save_site==0x8003bec8u || menu_save_site==0x8003bf18u);
 uint32_t continuation=(uint32_t)ctx->r4,mask=(uint32_t)ctx->r5;
 const bool final_tour=cb==0x8003004cu && null_results && continuation==0 && (mask==2 || mask==3) && MEM_W(0,0x80049190u)==9;
 if(cb==0x8003004cu){std::printf("[Stage99YC4 FinalEntry] site=%08x phase=%u mask=%u eligible=%d\n",menu_save_site,(unsigned)MEM_W(0,0x80049190u),mask,int(final_tour));std::fflush(stdout);}
 std::printf("[Stage99V EntryArgs] source=%s continuation=%08x requested_mask=%u state=%08x overlay=%u\n",results?"results-80026bc8":race_call?"progress-80035320":"menu",continuation,mask,cb,overlay);std::fflush(stdout);
 if(delete_call){
  if(s.active||postrace||copy_call||!v99::continuous()||!stage92b_armed()||!stage99v_reads_complete()||overlay!=3||(cb!=0x80035db0u&&cb!=0x80035d90u)||MEM_W(0,0x80147500u)!=2||MEM_W(0,0x80147508u)!=1||MEM_W(0,0x80147580u)!=0||MEM_W(0,0x8014e278u)!=0||MEM_W(0,0x8015098cu)!=0||delete_player!=0||delete_dev>=2||delete_idx>=6||uint32_t(MEM_W(0,0x80049c10u))!=delete_dev||uint32_t(MEM_W(0,0x80049c08u))!=delete_idx||continuation!=0x80035d90u||mask!=(1u<<delete_dev))refuse("delete entry contract");
  std::printf("[Stage99Z7B3 DeleteEntry] device=%u slot=%u mask=%u continuation=%08x\n",delete_dev,delete_idx,mask,continuation);std::fflush(stdout);
  stage99z6b1_prepare(rdram,27u+6u*delete_dev+delete_idx,mask);
  stage99v_tx_begin(mask);s={true,false,mask,continuation,0};
  std::printf("[Stage99V SlotTxnEnter] mask=%u continuation=%08x state=%08x\n",mask,continuation,cb);std::fflush(stdout);return true;
 }
 if(copy_call){
  if(s.active||!stage92b_armed()||overlay!=3||cb!=0x800312fcu||MEM_W(0,0x80147500u)!=2||MEM_W(0,0x80147508u)!=1||MEM_W(0,0x80147580u)!=0||continuation!=0x80032f5cu||!v99::copy_mask()||mask!=v99::copy_mask()||MEM_W(0,0x8014e278u)!=0)refuse("copy entry contract");
  stage99v_tx_begin(mask);s={true,false,mask,continuation,0};
  std::printf("[Stage99V SlotTxnEnter] copy destination=%u mask=%u\n",mask==2?1u:0u,mask);std::fflush(stdout);return true;
 }
 if(!postrace && (overlay!=3|| (cb!=0x80035db0u && cb!=0x80035d90u)))refuse("unclassified storage wrapper");
 if(s.active||!stage92b_armed()||MEM_W(0,0x80147500u)!=2||MEM_W(0,0x80147508u)!=1||mask>3|| (postrace ? (continuation!=(results&&!null_results?0x80027f78u:0u)||overlay!=3||(cb!=0x80026f7cu&&!final_tour)||!mask||(!results&&!(mask&2))) : continuation!=0x800364ccu)||MEM_W(0,0x8014e278u)!=0)refuse("entry contract");
 const uint32_t selected=(uint32_t)MEM_W(0,0x80049c10u), selected_slot=(uint32_t)MEM_W(0,0x80049c08u);
 std::printf("[Stage99V Selection] player=1 device=%u slot=%u mask=%u\n",selected,selected_slot,mask);std::fflush(stdout);
                                                                         
                                                                          
 const uint32_t pslot=(uint32_t)MEM_W(0,0x80150594u), pdev=(uint32_t)MEM_W(0,0x80150598u);
 const uint32_t p2slot=(uint32_t)MEM_W(0,0x80150930u), p2dev=(uint32_t)MEM_W(0,0x80150934u);
 const bool single=MEM_W(0,0x8015098cu)==0;
 const bool ready=v99::continuous() && stage99v_reads_complete();
 const bool matched=pslot==selected_slot && pdev==selected;
 const bool gamepak_menu=!postrace && ready && selected==0 && selected_slot==0 && (mask==0 || (mask==1 && single && matched && cb==0x80035db0u));
                                                                          
                                                                              
 const bool no_save_menu=!postrace && ready && single && matched && selected<2 && selected_slot==6 && mask==0;
 std::printf("[Stage99Z6B1 SelectionTrace] p1=%u/%u p2=%u/%u single=%d dirty=%u/%u mask=%u\n",pdev,pslot,p2dev,p2slot,int(single),(unsigned)MEM_W(0,0x80049c48u),(unsigned)MEM_W(0,0x80049c4cu),mask);std::fflush(stdout);
                                                                       
 const bool extra_menu=!postrace && ready && single && matched && selected<2 && selected_slot>=1 && selected_slot<6 && cb==0x80035db0u && (mask==0 || mask==(1u<<selected));
 if(!postrace && !gamepak_menu && !no_save_menu && !extra_menu && (selected!=1||selected_slot!=0))refuse("unsupported menu selection");
 if(extra_menu){std::printf("[Stage99Z7B2A ExtraEntry] device=%u slot=%u mask=%u\n",selected,selected_slot,mask);std::fflush(stdout);}
 if(gamepak_menu && mask==0){std::puts("[Stage99YC8B GamePakEntry] device=0 slot=0 mask=0 EEPROM read complete");std::fflush(stdout);}
 if(gamepak_menu){std::printf("[Stage99Z6B1 GamePakEntry] mask=%u\n",mask);std::fflush(stdout);}
 if(no_save_menu){std::puts("[Stage99Z6B1 NoSaveEntry] original slot=6 mask=0");std::fflush(stdout);}
                                                                        
                                                                    
 const uint32_t player_device=(uint32_t)MEM_W(0,0x80150598u), player_slot=(uint32_t)MEM_W(0,0x80150594u);
 const bool gamepak_results=results && v99::continuous() && cb==0x80026f7cu &&
     player_device==0 && player_slot==0 && stage99v_reads_complete();
 const bool no_save_results=results && ready && single && cb==0x80026f7cu && player_device<2 && player_slot==6;
 const bool extra_results=results && ready && single && cb==0x80026f7cu && player_device<2 && player_slot>=1 && player_slot<6 && (mask&(1u<<player_device));
 if(postrace && !gamepak_results && !no_save_results && !extra_results && (player_device!=1||player_slot!=0))refuse("postrace player storage selection");
 if(extra_results){std::printf("[Stage99Z7B2B ResultsEntry] device=%u slot=%u mask=%u continuation=%08x\n",player_device,player_slot,mask,continuation);std::fflush(stdout);}
 if(no_save_results){std::printf("[Stage99Z6B1 NoSaveResults] mask=%u\n",mask);std::fflush(stdout);}
 if(gamepak_results){std::printf("[Stage99YC8C GamePakResultsEntry] device=0 slot=0 mask=%u continuation=%08x\\n",mask,continuation);std::fflush(stdout);}
 if(!v99::is(v99::Mode::race)&&!v99::continuous()&&(postrace||mask!=0))refuse("read-only profile: no storage writes permitted");
 if(extra_results)stage99z6b1_prepare(rdram,15u+player_device*6u+player_slot,mask);
 else if(extra_menu)stage99z6b1_prepare(rdram,3u+selected*6u+selected_slot,mask);
 else if((gamepak_menu && mask==1)||no_save_menu||no_save_results)stage99z6b1_prepare(rdram,gamepak_menu?1u:2u,mask);
 stage99v_tx_begin(mask);s={true,false,mask,continuation,0};s.final_tour=final_tour;
 std::printf("[Stage99V SlotTxnEnter] mask=%u continuation=%08x state=%08x\n",mask,continuation,cb);std::fflush(stdout);return true;
}
static void leave(){auto& s=state;if(!s.active||!s.consumed)refuse("completion missing");auto cb=s.callback;const bool final_tour=s.final_tour;const unsigned completed_mask=s.mask,completed_site=menu_save_site;s={};std::puts("[Stage99V SlotTxnReturn] original continuation returned");std::fflush(stdout);stage99v_tx_done(cb);if(final_tour){std::printf("[Stage99YC6 FinalSaveReturn] site=%08x mask=%u original final-tour storage completed\n",completed_site,completed_mask);std::fflush(stdout);}}
}
extern "C" void stage99v_slot_write(unsigned block,unsigned len){
 auto& s=slot_sync99::state;if(!s.active||s.consumed){if(v99::is(v99::Mode::create))return;slot_sync99::refuse("EEPROM write outside active slot");}
 if(!(s.mask&1)||block>=64||!len||len%8||len>512-block*8)slot_sync99::refuse("unexpected write");
 for(unsigned i=block;i<block+len/8;++i){uint64_t bit=uint64_t(1)<<i;if(s.writes&bit)slot_sync99::refuse("duplicate EEPROM block");s.writes|=bit;}
}
extern "C" bool stage99yc5_final_wait_pending(){
 return slot_sync99::state.active && slot_sync99::state.final_tour;
}
extern "C" bool stage99v_slot_ack(uint8_t* rdram){
 auto& s=slot_sync99::state;if(!s.active||s.consumed)return false;
                                                                         
                                                                             
                                                                        
 if(MEM_W(0,0x80049bfcu)!=0|| (uint32_t)MEM_W(0,0x80049c04u)!=s.callback || s.writes!=((s.mask&1)?UINT64_MAX:0))slot_sync99::refuse("incomplete original transaction");
 stage99v_tx_ack(rdram,s.mask);s.consumed=true;
 std::printf("[Stage99V SlotTxnAck] mask=%u writes=%016llx continuation=%08x\n",s.mask,(unsigned long long)s.writes,s.callback);std::fflush(stdout);return true;
}







void stage99v_results_call(uint8_t* r,recomp_context* c){
 if(slot_sync99::results_call||slot_sync99::race_call)slot_sync99::refuse("nested results wrapper");
 slot_sync99::results_call=true;func_80035A30(r,c);slot_sync99::results_call=false;
 if(slot_sync99::menu_save_site){std::printf("[Stage99W V2 MenuSaveReturn] site=%08x continuation=00000000\n",slot_sync99::menu_save_site);std::fflush(stdout);}
}

                                                                                  
void stage99w_menu_results(uint8_t* r,recomp_context* c,unsigned site){
 if(slot_sync99::menu_save_site||slot_sync99::results_call||slot_sync99::race_call||slot_sync99::copy_call||slot_sync99::state.active||uint32_t(c->r4)!=0||(site!=0x8003bec8u&&site!=0x8003bf18u))slot_sync99::refuse("menu results caller contract");
 slot_sync99::menu_save_site=site;
 func_80026670(r,c);
 slot_sync99::menu_save_site=0;
}

void stage99v_copy_call(uint8_t* r,recomp_context* c){
 if(slot_sync99::copy_call||slot_sync99::results_call||slot_sync99::race_call)slot_sync99::refuse("nested copy wrapper");
 slot_sync99::copy_call=true;func_80035A30(r,c);slot_sync99::copy_call=false;
}

static void stage99z7b3_delete_call(uint8_t* r,recomp_context* c,unsigned dev,unsigned idx,unsigned player){
 using namespace slot_sync99;
 if(delete_call||copy_call||results_call||race_call||state.active)refuse("nested delete wrapper");
 delete_call=true;delete_dev=dev;delete_idx=idx;delete_player=player;
 func_80035A30(r,c);delete_call=false;
}
void stage99v_race_call(uint8_t* r,recomp_context* c){slot_sync99::race_call=true;func_80035A30(r,c);slot_sync99::race_call=false;}
