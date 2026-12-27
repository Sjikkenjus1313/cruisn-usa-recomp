#pragma once
#include <cstdio>
#include <cstdint>
#include <chrono>
#include <cmath>
// Temporary WSL bridge. All state is local; no network listener.
namespace stage99v {
struct Pad { unsigned buttons=0; int lt=0,rt=0,lx=0,ly=0,rx=0,ry=0; };
struct Guest { uint16_t buttons=0; int8_t x=0,y=0; };
inline long long monotonic_ns(){return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
inline bool valid(const Pad& p){ return p.buttons<=65535&&p.lt>=0&&p.lt<=255&&p.rt>=0&&p.rt<=255&&p.lx>=-32768&&p.lx<=32767&&p.ly>=-32768&&p.ly<=32767&&p.rx>=-32768&&p.rx<=32767&&p.ry>=-32768&&p.ry<=32767; }
inline int axis(int x){ const int dead=7849, a=x<0?-x:x, max=x<0?32768:32767; if(a<=dead)return 0; const int v=(80*(a-dead)+(max-dead)/2)/(max-dead);return x<0?-v:v; }
inline Guest map(Pad p,bool race,uint16_t gas,uint16_t brake){
 Guest g{}; if(!valid(p))return g; const auto b=p.buttons; g.x=(int8_t)axis(p.lx); if(b&4)g.x=-80; if(b&8)g.x=80; if((b&12)==12)g.x=0;
 if(g.x<0)g.buttons|=0x0200; if(g.x>0)g.buttons|=0x0100;
 if(b&0x10)g.buttons|=0x1000;
 if(race){
   // N64 gas/brake are digital buttons; analog trigger threshold only.
   bool go=p.rt>30, stop=p.lt>30;
   if(go){g.buttons|=(gas?gas:0x2000)|0x2000;g.y=80;}
   if(stop){g.buttons|=(brake?brake:0x0030)|0x0030;g.y=-80;}
   if(b&0x4000)g.buttons|=0x0001; // original C-Right display control
   if(b&0x8000)g.buttons|=0x8000; // original A: racer view
   if(b&(0x0200|0x1000))g.buttons|=0x0008; // RB or A: C-Up (manual gear up)
   if(b&(0x0100|0x2000))g.buttons|=0x0004; // LB or B: C-Down (manual gear down)
   // RS click is intentionally unassigned; C-Left deletes save slots.
   if(b&0x0020)g.buttons|=0x4000; // original B: music
 }else{
   g.y=(int8_t)axis(p.ly);if(b&1)g.y=80;if(b&2)g.y=-80;if((b&3)==3)g.y=0;
   if(g.y>0)g.buttons|=0x0800;if(g.y<0)g.buttons|=0x0400;
   if(b&0x1000)g.buttons|=0x8000;if(b&0x2000)g.buttons|=0x4000;
 }
 return g;
}
inline bool read(Pad& p,const char* path="stage99v/pad.state"){
 FILE* f=std::fopen(path,"r");if(!f)return false;
 long long stamp=0; int connected=0; unsigned buttons=0; Pad q{};char trailing=0;
 int n=std::fscanf(f,"%lld %d %u %d %d %d %d %d %d %c",&stamp,&connected,&buttons,&q.lt,&q.rt,&q.lx,&q.ly,&q.rx,&q.ry,&trailing);std::fclose(f);q.buttons=buttons;
 long long now=monotonic_ns();if(n!=9||connected!=1||stamp<0||now<stamp||now-stamp>200000000LL||!valid(q))return false;p=q;return true;
}
}
