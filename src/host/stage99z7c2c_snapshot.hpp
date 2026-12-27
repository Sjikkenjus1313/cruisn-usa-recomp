#include "bindings49.h"
#pragma once
#include <cstdint>
#include <cstdio>
namespace z7c2c {
constexpr uint32_t bytes=320u*240u*2u, limit=0x800000u;
struct Completed {
 uint32_t fb=0,cb=0,seg=0,serial=0;
 bool valid=false;
 static bool frame(uint32_t p){return p>=0x100000u && p<=limit-bytes && !(p&63u);}
 void publish(uint32_t address,uint32_t callback,uint32_t overlay,uint32_t n,
              uint32_t a,uint32_t b,uint32_t c){
  const uint32_t p=address&0xffffffu;
  fb=p;cb=callback;seg=overlay;serial=n;
  valid=n!=0 && frame(p) && (p==(a&0xffffffu)||p==(b&0xffffffu)||p==(c&0xffffffu));
 }
 bool choose(uint32_t dst,uint32_t &source)const{
  if(!valid||seg!=2||(cb!=E9_BIND_C9EF511189F9796BA22A&&cb!=E9_BIND_AFADB085D287E095FC67))return false;
  if((dst&0xff800000u)!=E9_BIND_AE056E11E2EC996FFA95)return false;
  uint32_t p=dst&0xffffffu;
  if((p&63u)||p<0x40000u||p>0x100000u-bytes)return false;
  if(p<fb+bytes && fb<p+bytes)return false;
  source=E9_BIND_AE056E11E2EC996FFA95|fb;
  return true;
 }
};
}
