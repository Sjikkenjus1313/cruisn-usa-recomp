#include "bindings49.h"
#pragma once
// Standalone Controller Pak block storage. No game data, no formatting or guest hooks.
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <mutex>
#include <cerrno>
#include "platform100.hpp"
#include <cstdio>
namespace pak99 {
constexpr unsigned card_size=32768, block_size=32, blocks=card_size/block_size, ram_size=0x400000;
using Image=std::array<uint8_t,card_size>;
inline void require(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
class Store {
 std::string path_; cusa100::Lock lock_; Image image_{}; std::mutex mu_; bool failed_=false;
 void commit(Image& next){
  try{cusa100::publish(path_,std::vector<uint8_t>(next.begin(),next.end()),true);image_=next;}
  catch(...){failed_=true;throw;}
 }
public:
 // Require an existing image: never silently create an unformatted or zero-filled card.
 explicit Store(const std::string& path):path_(path),lock_(path+".lock"){
  auto data=cusa100::read_exact(path_,card_size);std::copy(data.begin(),data.end(),image_.begin());
 }
 Store(const Store&)=delete;Store& operator=(const Store&)=delete;
 // A complete filesystem transaction uses the same lock and atomic commit as block I/O.
 Image snapshot(){std::lock_guard<std::mutex> guard(mu_);require(!failed_,"card poisoned");return image_;}
 template<class F> int edit(F fn){std::lock_guard<std::mutex> guard(mu_);require(!failed_,"card poisoned");Image next=image_;int rc=fn(next);if(rc==0 && next!=image_)commit(next);return rc;}

 // Logical block index (not wire address+CRC). Explicit channel 0, single bank only.
 void transfer(unsigned channel,unsigned block,uint8_t* ram,size_t capacity,uint32_t addr,bool write){
  std::lock_guard<std::mutex> guard(mu_); require(!failed_,"card poisoned after commit failure");
  require(channel==0&&block<blocks&&ram&&capacity>=ram_size,"unsupported card/channel/block/RAM");
  require(addr>=E9_BIND_AE056E11E2EC996FFA95&&addr<=E9_BIND_42F5B132F1C27F4415D5,"guest buffer outside KSEG0 4MiB"); unsigned phys=addr-E9_BIND_AE056E11E2EC996FFA95;
  if(!write){for(unsigned i=0;i<block_size;++i)ram[(phys+i)^3u]=image_[block*block_size+i];return;}
  Image next=image_;for(unsigned i=0;i<block_size;++i)next[block*block_size+i]=ram[(phys+i)^3u];if(next!=image_)commit(next);
 }
};
}
