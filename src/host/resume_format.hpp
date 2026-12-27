#include "bindings49.h"
#pragma once
#include "slot_format.hpp"
#include "resume_formats.hpp"
static void stage99g_resume_format(uint8_t* rdram,recomp_context* ctx,uint32_t site){
 const SlotFormatSpec* match=nullptr;size_t idx=0;
 for(size_t i=0;i<sizeof(resume_formats)/sizeof(*resume_formats);++i)if(resume_formats[i].site==site){match=&resume_formats[i];idx=i;break;}
 uint32_t sp=(uint32_t)ctx->r29,dst=(uint32_t)ctx->r4,fmt=(uint32_t)ctx->r5;std::string f,out;
 constexpr size_t cap=0xc4-0x54;
 if(!match||!slot99::valid(sp,0xd0)||(sp&3)||dst!=sp+0x54||fmt!=match->addr||!slot99::string_at(rdram,fmt,64,f)||f!=match->text||!slot99::render(rdram,ctx,f,out,cap)){
  std::fprintf(stderr,"[Stage99V Refuse] resume format pc=%08x dst=%08x sp=%08x fmt=%08x text=%s\n",site,dst,sp,fmt,f.c_str());std::fflush(stderr);std::abort();}
 if(v99::is(v99::Mode::resume)&&site==E9_BIND_C8B41D43E010F628F36C)stage99v_resume_prompt(rdram,out);
 for(size_t i=0;i<=out.size();++i)rdram[((dst+i)&0x3fffffu)^3u]=(i==out.size()?0:(unsigned char)out[i]);
 ctx->r2=(uint32_t)out.size();static bool seen[sizeof(resume_formats)/sizeof(*resume_formats)]={};
 if(!seen[idx]){seen[idx]=true;std::printf("[Stage99V ResumeFormat] pc=%08x fmt=%08x len=%zu\n",site,fmt,out.size());std::fflush(stdout);}
}
