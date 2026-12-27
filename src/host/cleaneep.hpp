#pragma once
// Stage 99E: Linux development storage. No ROM data or save data distributed.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <mutex>
#include <string>
#include "platform100.hpp"
extern "C" bool same21();
namespace save99 {
using Bytes=std::array<unsigned char,512>;
[[noreturn]] inline void fail(const char* operation){
 std::fprintf(stderr,"[Stage99V Refuse] EEPROM %s errno=%d\n",operation,errno);std::fflush(stderr);std::abort();
}
class Store {
 std::string path_; cusa100::Lock lock_; Bytes bytes_{}; std::mutex mu_;
public:
 explicit Store(const std::string& path) try:path_(path),lock_(path+".lock"){
  auto st=std::filesystem::symlink_status(path_);
  if(st.type()==std::filesystem::file_type::not_found){std::printf("[Stage99V SaveLoad] existing=0 bytes=512 blank=zero\n");}
  else{auto data=cusa100::read_exact(path_,512);std::copy(data.begin(),data.end(),bytes_.begin());std::printf("[Stage99V SaveLoad] existing=1 bytes=512\n");}
  std::fflush(stdout);
 }catch(const std::exception& e){std::fprintf(stderr,"[Stage100B2 EEPROM] %s\n",e.what());fail("open/lock");}
 Store(const Store&)=delete;Store& operator=(const Store&)=delete;
 ~Store()=default;
 void transfer(unsigned block,unsigned len,unsigned char* ram,unsigned phys,bool write){
  std::lock_guard<std::mutex> guard(mu_);
  if(!ram||block>=64||len%8||len>512-block*8||phys>=0x400000||len>0x400000-phys)fail("internal transfer bounds");
  if(!len)return;
  if(!write){for(unsigned i=0;i<len;++i)ram[(phys+i)^3u]=bytes_[block*8+i];return;}
  Bytes next=bytes_;for(unsigned i=0;i<len;++i)next[block*8+i]=ram[(phys+i)^3u];
  if(next==bytes_ && same21()){
   const auto disk=cusa100::read_exact(path_,bytes_.size());
   if(!std::equal(disk.begin(),disk.end(),bytes_.begin()))fail("EEPROM changed outside lock");
   return;
  }
  // Save each original long write as a complete atomic file; do not synthesize game records.
  try{cusa100::publish(path_,std::vector<uint8_t>(next.begin(),next.end()),true);}
  catch(const std::exception& e){std::fprintf(stderr,"[Stage100B2 EEPROM] %s\n",e.what());fail("publish");}
  bytes_=next;std::printf("[Stage99V SaveCommit] block=%u bytes=%u file_bytes=512\n",block,len);std::fflush(stdout);
 }
};
}
