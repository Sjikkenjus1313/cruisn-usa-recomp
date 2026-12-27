#pragma once
#include <cstdint>
namespace cusa100pad {
// SDL-standardized Xbox-style labels; no SDL dependency in the mapping itself.
struct Input { int16_t lx=0,ly=0,lt=0,rt=0; bool a=false,x=false,b=false,y=false,lb=false,rb=false,start=false,back=false; };
struct Guest { uint16_t buttons=0; int8_t x=0,y=0; };
inline Guest map(const Input& p,bool race,uint16_t gas,uint16_t brake){
 Guest g{};
 // Retain exact legacy left-stick and A/X behavior for the tested baseline.
 if(p.lx < -8000){g.buttons|=0x0200;g.x=-80;}
 if(p.lx > 8000){g.buttons|=0x0100;g.x=80;}
 if(p.ly < -8000){g.buttons|=race?0x2000:0x0800;g.y=80;}
 if(p.ly > 8000){g.buttons|=race?0x0030:0x0400;g.y=-80;}
 if(p.a)g.buttons|=race?0x2000:0x8000;
 if(p.x)g.buttons|=race?0x0030:0x4000;
 if(p.start)g.buttons|=0x1000;
 if(race){
  // Additional controls mirror the existing working keyboard guest masks.
  // N64 throttle/brake are digital: SDL trigger range is 0..32767.
  if(p.rt>4000){g.buttons|=(gas?gas:0x2000)|0x2000;g.y=80;}
  if(p.lt>4000){g.buttons|=(brake?brake:0x0030)|0x0030;g.y=-80;}
  if(p.y)g.buttons|=0x8000;
  if(p.b)g.buttons|=0x4000;
  if(p.rb)g.buttons|=0x0008;
  if(p.lb)g.buttons|=0x0004;
  if(p.back)g.buttons|=0x0001; // Original C-Right display control
 }
 return g;
}
}
