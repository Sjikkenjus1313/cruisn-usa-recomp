#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
namespace b1 {
using Eep=std::array<uint8_t,512>;using Note=std::array<uint8_t,2304>;
// EEPROM projection: occupancy byte 17; six 80-byte career records at 32.
// Controller note: occupancy 0x6f1; six records at 0x720.
inline bool allowed(unsigned scope,const Eep& old,const Eep& now,const Note& card,const Note& guest){
 if(card[0x6f1]!=guest[0x6f1]||!std::equal(card.begin()+0x720,card.end(),guest.begin()+0x720))return false;
 if(scope==1)return !(old[17]&1)&&now[17]==(old[17]|1)&&std::equal(old.begin()+112,old.end(),now.begin()+112);
 if(scope==2)return old[17]==now[17]&&std::equal(old.begin()+32,old.end(),now.begin()+32);
 return false;
}
}
