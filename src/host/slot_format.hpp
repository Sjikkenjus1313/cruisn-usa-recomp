#include "bindings49.h"
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <cstdint>
struct SlotFormatSpec {uint32_t site,addr;const char* text;};
#include "slot_formats.hpp"
namespace slot99 {
constexpr size_t cap=28; // sp+DC through sp+F7; next live word at sp+F8
inline bool valid(uint32_t p,size_t n){return p>=E9_BIND_AE056E11E2EC996FFA95 && p<E9_BIND_F61B1F1F3F2A78B5D75E && n<=E9_BIND_F61B1F1F3F2A78B5D75E-p;}
inline unsigned char get(const uint8_t* ram,uint32_t a){return ram[(a&0x3fffffu)^3u];}
inline bool string_at(const uint8_t* ram,uint32_t p,size_t limit,std::string& out){out.clear();for(size_t i=0;i<limit;++i){if(!valid(p+i,1))return false;auto c=get(ram,p+i);if(!c)return true;out+=char(c);}return false;}
inline bool render(const uint8_t* ram,const recomp_context* c,const std::string& fmt,std::string& out,size_t cap=slot99::cap){
 if(cap<1||cap>112)return false;
 out.clear();unsigned arg=0;uint32_t sp=(uint32_t)c->r29;
 auto next=[&](uint32_t& v){if(arg>=8)return false;if(arg==0)v=(uint32_t)c->r6;else if(arg==1)v=(uint32_t)c->r7;else{uint32_t p=sp+0x10+4*(arg-2);if(!valid(p,4))return false;std::memcpy(&v,ram+(p&0x3fffffu),4);}++arg;return true;};
 auto digit=[](char a){return a>='0'&&a<='9';};
 for(size_t i=0;i<fmt.size();){
  if(fmt[i]!='%'){out+=fmt[i++];if(out.size()>=cap)return false;continue;}
  ++i;if(i==fmt.size())return false;if(fmt[i]=='%'){out+='%';++i;if(out.size()>=cap)return false;continue;}
  std::string spec="%";while(i<fmt.size()&&std::strchr("-+ #0",fmt[i]))spec+=fmt[i++];
  unsigned width=0;while(i<fmt.size()&&digit(fmt[i])){width=width*10+fmt[i]-'0';if(width>=cap)return false;spec+=fmt[i++];}
  int precision=-1;if(i<fmt.size()&&fmt[i]=='.'){spec+=fmt[i++];precision=0;while(i<fmt.size()&&digit(fmt[i])){precision=precision*10+fmt[i]-'0';if(precision>=int(cap))return false;spec+=fmt[i++];}}
  // N64 o32 long is 32 bits. Don't forward length modifiers to host varargs.
  bool lng=i<fmt.size()&&fmt[i]=='l';if(lng)++i;if(i>=fmt.size())return false;
  char conv=fmt[i++];if(!std::strchr("diuxXocs",conv)|| (lng&&(conv=='c'||conv=='s')))return false;
  // Reject flag/precision combinations not defined for c/s. No floats, %n, * or host pointers.
  if((conv=='c'||conv=='s')&&spec.find_first_of("+ #0",1)!=std::string::npos)return false;
  if(conv=='c'&&precision>=0)return false;
  spec+=conv;uint32_t value;if(!next(value))return false;char buf[112];int n=-1;
  if(conv=='d'||conv=='i')n=std::snprintf(buf,cap,spec.c_str(),(int32_t)value);
  else if(conv=='c')n=std::snprintf(buf,cap,spec.c_str(),(int)(value&255));
  else if(conv=='s'){std::string str;if(!string_at(ram,value,256,str))return false;n=std::snprintf(buf,cap,spec.c_str(),str.c_str());}
  else n=std::snprintf(buf,cap,spec.c_str(),(unsigned)value);
  if(n<0||size_t(n)>=cap||out.size()+size_t(n)>=cap)return false;out.append(buf,size_t(n));
 }return true;
}
}
static void stage99v_slot_format(uint8_t* rdram,recomp_context* ctx,uint32_t site){
 const SlotFormatSpec* match=nullptr;size_t idx=0;for(size_t i=0;i<sizeof(slot_formats)/sizeof(*slot_formats);++i)if(slot_formats[i].site==site){match=&slot_formats[i];idx=i;break;}
 uint32_t sp=(uint32_t)ctx->r29,dst=(uint32_t)ctx->r4,fmt=(uint32_t)ctx->r5;std::string f,out;
 if(!match||!slot99::valid(sp,0x110)||(sp&3)||dst!=sp+0xdc||fmt!=match->addr||!slot99::string_at(rdram,fmt,64,f)||f!=match->text||!slot99::render(rdram,ctx,f,out)){
  std::fprintf(stderr,"[Stage99V Refuse] slot format pc=%08x dst=%08x sp=%08x fmt=%08x text=%s\n",site,dst,sp,fmt,f.c_str());std::fflush(stderr);std::abort();}
 for(size_t i=0;i<=out.size();++i)rdram[((dst+i)&0x3fffffu)^3u]=(i==out.size()?0:(unsigned char)out[i]);
 ctx->r2=(uint32_t)out.size();static bool seen[sizeof(slot_formats)/sizeof(*slot_formats)]={};if(!seen[idx]){seen[idx]=true;std::printf("[Stage99V Format] pc=%08x fmt=%08x len=%zu\n",site,fmt,out.size());std::fflush(stdout);}
}
