#include "bindings49.h"
#pragma once
// Candidate HLE of the original high-level PFS calls, not installed in live game.
#include "pak_notes.hpp"
#include "pak_abi.hpp"
namespace pak99 {
constexpr uint32_t pfs_context=E9_BIND_0A471646075D4BB8F20C; // second 120-byte entry after cartridge
inline bool range(uint32_t p,unsigned n){return p>=E9_BIND_AE056E11E2EC996FFA95&&uint64_t(p)+n<=E9_BIND_5008BAA58F96EA4A5F79;}
inline uint8_t get8(const uint8_t* r,uint32_t p){return r[(p-E9_BIND_AE056E11E2EC996FFA95)^3u];}
inline void set32(uint8_t* r,uint32_t p,uint32_t v){require(range(p,4)&&!(p&3),"bad word output");for(unsigned i=0;i<4;++i)r[((p-E9_BIND_AE056E11E2EC996FFA95)+i)^3u]=v>>(24-8*i);}
inline bool word_range(uint32_t p){return range(p,4)&&!(p&3);}
inline void initialize_candidate(uint8_t* r,size_t cap){require(r&&cap>=ram_size,"RAM capacity");set32(r,pfs_context,1);set32(r,pfs_context+4,si_queue);set32(r,pfs_context+8,0);}
// Only the high-level service is emulated: no fake low-level OS state or device announcement.
class GuestNotes {
 Notes& notes_;
public:
 explicit GuestNotes(Notes& n):notes_(n){}
 int invoke(uint32_t pc,uint8_t* r,size_t cap,recomp_context& c){
  const uint32_t p=c.r4,a=c.r5,b=c.r6,d=c.r7,sp=c.r29;
  if(!r||cap<ram_size||p!=pfs_context||guest_word(r,cap,p)!=1||guest_word(r,cap,p+4)!=si_queue||guest_word(r,cap,p+8)!=0)return 5;
  if(pc==E9_BIND_02D9255A611FE56FE517){if(!word_range(a))return 5;set32(r,a,notes_.stats().pages*256);return 0;}
  if(pc==E9_BIND_E7DD79EF0E4D7171B34F){if(!word_range(a)||!word_range(b)||a==b)return 5;auto s=notes_.stats();set32(r,a,16);set32(r,b,s.notes);return 0;}
  if(!range(sp,28)||sp&3)return 5;
  uint32_t arg4=guest_word(r,cap,sp+16),arg5=guest_word(r,cap,sp+20);
  if(pc==E9_BIND_FC8969FCBD921078C48D){if(b>1)return 5;return notes_.transfer(int32_t(a),d,arg4,r,cap,arg5,b==1);}
  if(pc!=E9_BIND_9A631AC57879901832F6&&pc!=E9_BIND_1D577D6AE558651F65A1)return 5;
  Key k{};k.company=uint16_t(a);k.game=b;
  if((d&&!range(d,16))||(arg4&&!range(arg4,4)))return 5;
  if(d)for(unsigned i=0;i<16;++i)k.name[i]=get8(r,d+i);
  if(arg4)for(unsigned i=0;i<4;++i)k.ext[i]=get8(r,arg4+i);
  int slot=-1,rc;
  uint32_t out=pc==E9_BIND_9A631AC57879901832F6?arg5:guest_word(r,cap,sp+24);
  if(!word_range(out))return 5;
  if(pc==E9_BIND_9A631AC57879901832F6)rc=notes_.find(k,slot,d!=0,arg4!=0);
  else {if(!d||!arg4)return 5;rc=notes_.allocate(k,arg5,slot);}
  set32(r,out,uint32_t(slot));return rc;
 }
 void call(uint32_t pc,uint8_t* r,size_t cap,recomp_context& c){c.r2=invoke(pc,r,cap,c);}
};
}
