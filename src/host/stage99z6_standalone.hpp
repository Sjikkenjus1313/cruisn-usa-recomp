#include "bindings49.h"
#pragma once
// Linux/WSL standalone bootstrap. Existing initialized saves only.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include <filesystem>
#include <stdexcept>
#include <fstream>
#include <chrono>
#include "stage99z6b_profile.hpp"
#ifndef _WIN32
extern char **environ;
#endif
namespace z6 {
namespace fs=std::filesystem;
inline constexpr const char* marker="Cruisn standalone Z6 initialized profile v1\n";
inline constexpr const char* rom_sha="86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6";
inline void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline bool regular(const fs::path& p){return fs::is_regular_file(fs::symlink_status(p));}
inline bool directory(const fs::path& p){return fs::is_directory(fs::symlink_status(p));}
inline constexpr std::pair<const char*,const char*> envs[]={
 {"CRUISN_AUDIO_STAGE8","fiber"},{"CRUISN_AUDIO_STAGE9","vi"},{"CRUISN_AUDIO_STAGE11","bootstrap"},{"CRUISN_AUDIO_STAGE13","rom-banks"},{"CRUISN_AUDIO_STAGE14","asset-payload"},{"CRUISN_AUDIO_STAGE25","recover"},{"CRUISN_AUDIO_STAGE31","recover-entries"},{"CRUISN_STAGE99V_MODE","continuous"},{"CRUISN_STAGE99YC3_FRAME_LIMIT","0"},{"CRUISN_STAGE99Z1_NATIVE_VERIFY","1"},{"CRUISN_STAGE99Z2_NATIVE_VERIFY","1"},{"CRUISN_STAGE99Z3_NATIVE_VERIFY","1"}};
inline bool capture(const std::string& s){for(const char* base:{"reloaded_note.bin","race_note.bin","menu_note.bin","source_note.bin"}){std::string b=base;if(s==b)return true;if(s.compare(0,b.size()+1,b+".")==0&&s.size()>b.size()+1&&s.find_first_not_of("0123456789",b.size()+1)==std::string::npos)return true;}return false;}
// Keep the lock open for the process lifetime, including legacy _exit paths.
inline cusa100::Lock* profile_lock=nullptr; // process lifetime, including immediate exit
inline bool fresh=false;
inline z6b::State first_state=z6b::State::new_card;
inline int set_config(const char* name,const char* value){
#ifdef _WIN32
 return _putenv_s(name,value);
#else
 return ::setenv(name,value,1);
#endif
}
inline void prepare(){
#ifdef _WIN32
 char** inherited=_environ;
#else
 char** inherited=environ;
#endif
 for(char** e=inherited;e&&*e;++e)require(std::strncmp(*e,"CRUISN_",7)!=0&&std::strncmp(*e,"STAGE92_REFERENCE=",18)!=0,"remove inherited CRUISN_* or STAGE92_REFERENCE variables");
 require(regular("cruisn.z64"),"missing compatible cruisn.z64");
 require(!profile_lock,"profile already prepared");
 profile_lock=new cusa100::Lock(".stage99z6.lock");
 if(!fs::exists(fs::symlink_status(".stage99z6"))){
   // Only initialize a genuinely new profile; never adopt or overwrite existing saves.
   if(!fs::exists(fs::symlink_status("stage99v")))fs::create_directory("stage99v");
   require(directory("stage99v")&&fs::is_empty("stage99v"),"unmarked nonempty save directory; preserve it for inspection");
   z6b::publish(".stage99z6",reinterpret_cast<const uint8_t*>(z6b::fresh_marker),std::strlen(z6b::fresh_marker),false,".");
 }
 require(regular(".stage99z6"),"invalid profile marker type");
 std::ifstream m(".stage99z6",std::ios::binary);std::string line;std::getline(m,line);require(m.good()&&(line+"\n"==marker||line+"\n"==z6b::fresh_marker)&&m.peek()==EOF,"invalid profile marker");fresh=line+"\n"==z6b::fresh_marker;
 require(directory("stage99v"),"missing regular save directory");
 if(fresh)first_state=z6b::inspect();
 else {
 require(regular("stage99v/controller1.mpk")&&fs::file_size("stage99v/controller1.mpk")==32768,"invalid initialized Controller Pak");
 require(regular("stage99v/cruisn-us-v1.2.eep")&&fs::file_size("stage99v/cruisn-us-v1.2.eep")==512,"invalid initialized EEPROM");
 }
 require(regular("cruisn.z64")&&fs::file_size("cruisn.z64")>0&&fs::file_size("cruisn.z64")<=64u*1024u*1024u,"missing/invalid ROM file");
 require(!fs::exists(fs::symlink_status("stage99v/pad.state")),"remove external diagnostic pad.state before standalone launch");
 for(auto& e:envs)require(set_config(e.first,e.second)==0,"native configuration failed");
 if(fresh&&first_state!=z6b::State::promote){require(set_config("CRUISN_STAGE99V_MODE","create")==0&&set_config("CRUISN_STAGE99Z6B_FRESH","1")==0,"fresh config");}
}
inline void archive_captures(){
 std::vector<fs::path> old;for(auto& entry:fs::directory_iterator("stage99v")){if(capture(entry.path().filename().string())){require(regular(entry.path()),"capture is not regular file");old.push_back(entry.path());}}
 if(old.empty())return;
 if(!fs::exists(fs::symlink_status("stage99v/history")))fs::create_directory("stage99v/history");
 require(directory("stage99v/history"),"capture history is not regular directory");
 fs::path d; bool created=false;
 const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
 for(unsigned i=0;i<1000&&!created;++i){d=fs::path("stage99v/history")/("session-"+std::to_string(stamp)+"-"+std::to_string(i));created=fs::create_directory(d);}
 require(created,"create capture history");
 for(auto& p:old)fs::rename(p,d/p.filename());
 std::printf("[Stage99Z6 CaptureArchive] files=%zu\n",old.size());
}
// SHA-256 over the actual bytes loaded by main, independent of external programs.
inline uint32_t rot(uint32_t x,unsigned r){return (x>>r)|(x<<(32-r));}
inline std::string digest(const uint8_t* data,size_t size){
 const uint32_t k[]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,E9_BIND_60479B373E81026F9701,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
 uint32_t h[]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
 const uint64_t bits=uint64_t(size)*8;const size_t padded=((size+9+63)/64)*64;
 for(size_t offset=0;offset<padded;offset+=64){uint32_t w[64]{};for(unsigned j=0;j<64;++j){size_t p=offset+j;uint8_t byte=p<size?data[p]:p==size?0x80:p>=padded-8?uint8_t(bits>>(8*(padded-1-p))):0;w[j/4]=(w[j/4]<<8)|byte;}
 for(unsigned j=16;j<64;++j){auto a=w[j-15],b=w[j-2];w[j]=w[j-16]+(rot(a,7)^rot(a,18)^(a>>3))+w[j-7]+(rot(b,17)^rot(b,19)^(b>>10));}
 uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],x=h[7];for(unsigned j=0;j<64;++j){uint32_t t=x+(rot(e,6)^rot(e,11)^rot(e,25))+((e&f)^(~e&g))+k[j]+w[j],u=(rot(a,2)^rot(a,13)^rot(a,22))+((a&b)^(a&c)^(b&c));x=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+u;}uint32_t v[]={a,b,c,d,e,f,g,x};for(unsigned j=0;j<8;++j)h[j]+=v[j];}
 char result[65];for(unsigned j=0;j<8;++j)std::snprintf(result+j*8,9,"%08x",h[j]);return result;
}
inline void finish_verified_profile(){if(fresh){
 require(z6b::inspect()==first_state,"fresh profile changed during startup");
 if(first_state==z6b::State::new_card)z6b::make_card();
 if(first_state==z6b::State::promote){z6b::publish(".stage99z6",reinterpret_cast<const uint8_t*>(marker),std::strlen(marker),true,".");std::puts("STAGE99Z6B_FRESH_PROFILE_RELOAD_READY");}
 else {std::puts("[Stage99Z6B NativeConfig] fresh profile; original game will initialize saves");std::fflush(stdout);return;}
 }archive_captures();std::puts("[Stage99Z6 NativeConfig] ROM SHA256 verified; initialized persistent saves; no launcher, debugger, socket sink or renderer library");std::fflush(stdout);}
inline void validate_rom(const std::vector<uint8_t>& rom){require(digest(rom.data(),rom.size())==rom_sha,"unsupported ROM SHA256 (requires the supported US v1.2 ROM)");}
inline std::vector<uint8_t> load_rom(){
 require(regular("cruisn.z64"),"Place your legally obtained compatible ROM named cruisn.z64 beside the executable.");
 const auto n=fs::file_size("cruisn.z64");require(n>0&&n<=64u*1024u*1024u,"invalid ROM size");
 auto rom=cusa100::read_exact("cruisn.z64",size_t(n));validate_rom(rom);return rom;
}
inline void check_rom(const std::vector<uint8_t>& rom){validate_rom(rom);finish_verified_profile();}
}
