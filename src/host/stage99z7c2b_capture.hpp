#include "bindings49.h"
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>
#include <array>
#include <utility>
namespace z7c2b {
constexpr unsigned pixels=320*240, retain=420, post=45, maxevents=2048, maxcaptures=3;
constexpr uint32_t race=E9_BIND_AC6DF3689325A1898E07, transition=E9_BIND_672475F59F44009191DB;
// All functions are invoked synchronously on the guest renderer thread.
struct Event { uint32_t pc,w0,w1,w3,w5,texture,target,mode,top_before,top_after; };
struct Frame {
 uint32_t number=0,cb=0,seg=0,fb=0,dl=0,end=0,cimg=0,before=0,after=0,overflow=0;
 std::vector<Event> events;
 std::array<uint16_t,pixels> image{};
};
struct Capture {
 std::deque<Frame> ring;
 Frame cur;
 bool active=false, triggered=false, done=false;
 unsigned remaining=0, completed=0;
 std::vector<uint8_t> probes;
 bool probe_pending=false;
 // Explicit little-endian record header: kind, frame, callback, framebuffer,
 // texture address, payload length. Raw RDRAM bytes retain host word order.
 void record(uint32_t kind,uint32_t texture,const uint8_t* bytes,uint32_t size){
  uint32_t fields[]={kind,cur.number,cur.cb,cur.fb,texture,size};
  auto* b=reinterpret_cast<const uint8_t*>(fields);
  probes.insert(probes.end(),b,b+sizeof(fields));probes.insert(probes.end(),bytes,bytes+size);
 }
 bool probing()const{return active && triggered && remaining>=post-3;}
 void probe_before(const uint8_t* ram,const uint8_t* tmem,uint32_t texture,uint32_t target){
  probe_pending=false;
  if(!probing() || target!=cur.fb || (texture!=0x50200u && texture!=0x51100u))return;
  // Bounded to four frames and two known top-strip textures; no arbitrary RAM dump.
  if(probes.size()>4u*1024u*1024u)return;
  probe_pending=true;record(2,texture,ram+texture,3840);record(3,texture,tmem,4096);record(4,texture,ram+cur.fb,5120);
 }
 void probe_after(const uint8_t* ram,uint32_t texture,uint32_t target){
  if(!probe_pending)return;probe_pending=false;
  if(!probing() || target!=cur.fb || (texture!=0x50200u && texture!=0x51100u))return;
  record(5,texture,ram+cur.fb,5120);
 }
 bool write_probes(const char* path){
  FILE* f=std::fopen(path,"wbx");if(!f)return false;
  bool ok=std::fwrite("CUSAPRB1",1,8,f)==8;
  if(ok && !probes.empty())ok=std::fwrite(probes.data(),1,probes.size(),f)==probes.size();
  if(std::fclose(f)!=0)ok=false;return ok;
 }
 uint32_t prev=0, transition_frame=0;
 uint32_t top(const uint8_t* ram) const {
  if(!active || cur.fb>0x800000u-pixels*2u)return 0;
  uint32_t h=2166136261u;
  for(unsigned i=0;i<320*8*2;++i) h=(h^ram[cur.fb+i])*16777619u;
  return h;
 }
 void start(const uint8_t* ram,uint32_t n,uint32_t cb,uint32_t seg,uint32_t fb,uint32_t dl,uint32_t end){
  active=false;
#ifdef CUSA100_DISABLE_FRAME_CAPTURE
  return; // release-candidate build: no multi-hundred-MB diagnostic frame dumps
#endif
  if(done)return;
  if(!triggered && prev==race && cb==transition && seg==2 && !ring.empty()){
   triggered=true;remaining=post;transition_frame=n;probes.clear();
   std::printf("[Stage99Z7C2B2 Trigger] frame=%u retained=%zu\n",n,ring.size());
  }
  prev=cb;
  if(!triggered && !(cb==race && seg==2)){ring.clear();return;}
  if(fb<0x100000u || fb>0x800000u-pixels*2u)return;
  cur=Frame{};cur.number=n;cur.cb=cb;cur.seg=seg;cur.fb=fb;cur.dl=dl;cur.end=end;
  active=true;cur.before=top(ram);
  if(probing())record(1,0x50200u,ram+0x50200u,pixels*2u);
 }
 void event(Event e){if(!active)return;bool rect=(e.w0>>24)==0xe4u || (e.w0>>24)==0xe5u; if(cur.events.size()<(rect?maxevents:1536u))cur.events.push_back(e);else ++cur.overflow;}
 bool write(const char* path){
  // x86/WSL little-endian file, fixed-size words; no struct padding on disk.
  FILE* f=std::fopen(path,"wbx");if(!f)return false;
  bool ok=true;auto w=[&](const void* p,size_t n){if(ok && std::fwrite(p,1,n,f)!=n)ok=false;};
  const char magic[8]={'C','U','S','A','F','R','M','1'};w(magic,8);
  uint32_t meta[]={320,240,(uint32_t)ring.size(),transition_frame};w(meta,sizeof(meta));
  for(auto& a:ring){uint32_t fields[]={a.number,a.cb,a.seg,a.fb,a.dl,a.end,a.cimg,a.before,a.after,a.overflow,(uint32_t)a.events.size()};w(fields,sizeof(fields));
   for(auto& e:a.events){uint32_t v[]={e.pc,e.w0,e.w1,e.w3,e.w5,e.texture,e.target,e.mode,e.top_before,e.top_after};w(v,sizeof(v));}
   w(a.image.data(),a.image.size()*sizeof(uint16_t));
  }
  if(std::fclose(f)!=0)ok=false;return ok;
 }
 void finish(const uint8_t* ram,const uint16_t* image,uint32_t target){
  if(!active)return;cur.cimg=target;cur.after=top(ram);std::memcpy(cur.image.data(),image,pixels*2u);
  active=false;ring.push_back(std::move(cur));
  if(!triggered){while(ring.size()>retain)ring.pop_front();return;}
  if(--remaining==0){++completed;char frames[80],probe[80];
   std::snprintf(frames,sizeof(frames),"stage99z7c2b2_frames_%u.bin",completed);
   std::snprintf(probe,sizeof(probe),"stage99z7c2b2_probe_%u.bin",completed);
   bool ok=write(frames),pok=write_probes(probe);
   std::printf("[Stage99Z7C2B2 Capture] index=%u frames=%zu transition=%u %s probe=%s\n",completed,ring.size(),transition_frame,ok?"PASS":"FAIL",pok?"PASS":"FAIL");std::fflush(stdout);
   ring.clear();probes.clear();triggered=false;done=completed>=maxcaptures || !ok || !pok; }
 }
};
static Capture capture;
}
