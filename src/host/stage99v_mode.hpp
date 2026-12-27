#pragma once
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <atomic>
namespace v99 {
enum class Mode { create, race, resume, to_game, to_card, continuous };
inline std::atomic<bool> creation_promoted{false};
inline Mode mode(){static const Mode value=[](){const char* p=std::getenv("CRUISN_STAGE99V_MODE");
 if(p){if(!std::strcmp(p,"continuous"))return Mode::continuous;if(!std::strcmp(p,"create"))return Mode::create;if(!std::strcmp(p,"race"))return Mode::race;if(!std::strcmp(p,"resume"))return Mode::resume;if(!std::strcmp(p,"to-game"))return Mode::to_game;if(!std::strcmp(p,"to-card"))return Mode::to_card;}
 std::fputs("[Stage99V Refuse] explicit diagnostic profile required\n",stderr);std::abort();}();return creation_promoted.load(std::memory_order_acquire)?Mode::continuous:value;}
inline void promote_creation(){if(mode()!=Mode::create||creation_promoted.exchange(true,std::memory_order_acq_rel)){std::fputs("[Stage99Z6C Refuse] invalid mode transition\n",stderr);std::abort();}}
inline bool is(Mode m){return mode()==m;}
inline bool continuous(){return is(Mode::continuous);}
inline unsigned current_copy_mask=0;
inline unsigned copy_mask(){return continuous()?current_copy_mask:is(Mode::to_game)?1:is(Mode::to_card)?2:0;}
}
