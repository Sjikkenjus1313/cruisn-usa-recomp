#include "bindings49.h"
#pragma once
// Offline candidate for the recovered synchronous block ABI. No global hook.
#include "pak_store.hpp"
#include "recomp.h"
namespace pak99 {
constexpr uint32_t si_queue=E9_BIND_D59CD32B5750DC9FD329;
inline uint32_t guest_word(const uint8_t* ram, size_t capacity, uint32_t p){
 require(ram && capacity>=ram_size && p>=E9_BIND_AE056E11E2EC996FFA95 && p<=E9_BIND_6E0AB306D2DDA61BADD8 && (p&3u)==0,"invalid guest word");
 uint32_t v=0;for(unsigned i=0;i<4;++i)v=(v<<8)|ram[((p-E9_BIND_AE056E11E2EC996FFA95)+i)^3u];return v;
}
inline void block_call(Store& card,uint8_t* ram,size_t capacity,recomp_context& ctx,bool write){
 const uint32_t queue=uint32_t(ctx.r4),channel=uint32_t(ctx.r5),block=uint32_t(ctx.r6)&0xffffu,addr=uint32_t(ctx.r7);
 require(queue==si_queue&&channel==0,"unsupported SI queue/channel");
 require(ram&&capacity>=ram_size&&addr>=E9_BIND_AE056E11E2EC996FFA95&&addr<=E9_BIND_42F5B132F1C27F4415D5,"invalid block buffer");
 uint32_t force=0;
 if(write){const uint32_t sp=uint32_t(ctx.r29);require(sp>=E9_BIND_AE056E11E2EC996FFA95&&sp<=E9_BIND_620346F40CB458A21AED&&(sp&3u)==0,"invalid stack argument");force=guest_word(ram,capacity,sp+16);}
 // Original routine explicitly skips non-forced writes to blocks 1..6.
 if(write && block>=1 && block<=6 && force!=1){ctx.r2=0;return;}
 // Single bank only: the bank-select command at block 0x400 may select bank zero.
 // This deliberately rejects other bank probes pending actual device initialization.
 if(block==0x400u){
  require(write,"bank-select read unsupported");
  for(unsigned i=0;i<32;++i)require(ram[((addr-E9_BIND_AE056E11E2EC996FFA95)+i)^3u]==0,"nonzero bank unsupported");
  ctx.r2=0;return;
 }
 require(block<blocks,"unsupported block");
 card.transfer(channel,block,ram,capacity,addr,write);ctx.r2=0;
}
}
