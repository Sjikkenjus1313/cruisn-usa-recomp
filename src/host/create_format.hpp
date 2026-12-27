#include "bindings49.h"
#pragma once
#include "slot_format.hpp"
#include "create_fmt.hpp"
// Only the verified 8003F92C call. The original overlay BSS ends at
// 800501F0, and the fixed destination starts at 80050150: 160 bytes.
static void stage99v_create_format(uint8_t* rdram,recomp_context* ctx){
 constexpr uint32_t dst=E9_BIND_FE8345B897F100A467BE,fmt=E9_BIND_8C5DAD4B25DE451C76E4,suffix=E9_BIND_3BB3611B3E177B25D9B5;
 constexpr size_t cap=E9_BIND_65F1F66C96F2EF542273-dst;
 std::string f,s,out;uint32_t sp=ctx->r29;
 const char* why=nullptr;
 if(uint32_t(ctx->r4)!=dst||uint32_t(ctx->r5)!=fmt||uint32_t(ctx->r6)!=1||uint32_t(ctx->r7)!=suffix)why="arguments";
 else if((sp&3)||!slot99::valid(sp,0x28)||!slot99::valid(dst,cap))why="guest bounds";
 else if(!slot99::string_at(rdram,fmt,suffix-fmt,f)||f!=create_fmt)why="format ROM mismatch";
 else if(!slot99::string_at(rdram,suffix,E9_BIND_25C2729ACF8664545506-suffix,s)||s!=create_suffix)why="suffix ROM mismatch";
 else {
  // Exactly one %i and one %s, as verified during ROM preflight.
  auto i=f.find("%i"), j=f.find("%s");
  if(i==std::string::npos||j==std::string::npos||i>=j||f.find('%')!=i||f.find('%',i+2)!=j||f.find('%',j+2)!=std::string::npos)why="format shape";
  else {out=f.substr(0,i)+"1"+f.substr(i+2,j-i-2)+create_compact_suffix+f.substr(j+2);if(out.size()>=cap)why="output exceeds BSS";}
 }
 if(why){std::fprintf(stderr,"[Stage99V Refuse] create format reason=%s dst=%08x fmt=%08x sp=%08x suffix_len=%zu output_len=%zu cap=%zu\n",why,(unsigned)ctx->r4,(unsigned)ctx->r5,sp,s.size(),out.size(),cap);std::fflush(stderr);std::abort();}
 for(size_t i=0;i<=out.size();++i)rdram[((dst+i)&0x3fffffu)^3u]=i==out.size()?0:(unsigned char)out[i];
 ctx->r2=out.size();std::printf("[Stage99V CreateFormat] len=%zu suffix_len=%zu cap=%zu exact_ROM_inputs=1 compact_prompt=1\n",out.size(),s.size(),cap);std::fflush(stdout);
}
