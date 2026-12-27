#include "bindings49.h"
#pragma once
#include "slot_format.hpp"
static void stage99v_copy_format(uint8_t* r,recomp_context* c,uint32_t site){
 uint32_t addr=0,offset=0,frame=0; const char* expected=nullptr;
 switch(site){
 case E9_BIND_6BD8B544ABAB3207E701:addr=E9_BIND_5CD61FF560265CA2DE8C;offset=0x34;frame=0x70;expected="PAK %i\n";break;
 case E9_BIND_09CEA87244DBCAEE46B4:addr=E9_BIND_9A3FBF0722AFBB28ADFC;offset=0x74;frame=0xf0;expected="ALL SAVED GAMES ON THE\nGAME PAK WILL BE LOST.\nCONTINUE WITH COPY?";break;
 case E9_BIND_3B90F79B12CBA148C1DC:addr=E9_BIND_732CA278C3CFD6F23C3A;offset=0x74;frame=0xf0;expected="ALL SAVED GAMES ON\nCONTROLLER PAK %i WILL BE\nLOST. CONTINUE WITH COPY?";break;
 }
 const uint32_t sp=c->r29,dst=c->r4,fmt=c->r5;std::string f,out;
 // 112 is the existing formatter's limit. All three messages fit comfortably.
 if(!expected||!slot99::valid(sp,frame)||(sp&3)||dst!=sp+offset||fmt!=addr||!slot99::string_at(r,fmt,112,f)||f!=expected||((site!=E9_BIND_09CEA87244DBCAEE46B4)&&uint32_t(c->r6)!=1)||!slot99::render(r,c,f,out,frame==0x70?60:112)){
  std::fprintf(stderr,"[Stage99V Refuse] copy format pc=%08x dst=%08x sp=%08x fmt=%08x arg=%u\n",site,dst,sp,fmt,(unsigned)c->r6);std::fflush(stderr);std::abort();
 }
 for(unsigned i=0;i<=out.size();++i)r[((dst+i)&0x3fffffu)^3u]=(i==out.size()?0:(uint8_t)out[i]);c->r2=out.size();
 static unsigned seen=0;unsigned bit=site==E9_BIND_6BD8B544ABAB3207E701?1:site==E9_BIND_09CEA87244DBCAEE46B4?2:4;if(!(seen&bit)){seen|=bit;std::printf("[Stage99V CopyFormat] pc=%08x len=%zu\n",site,out.size());std::fflush(stdout);}
}
