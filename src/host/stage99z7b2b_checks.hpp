#pragma once
#include "stage99z7b2a_checks.hpp"
namespace z7b2b {
template<class T> inline bool records(const T& a,const T& b,unsigned occ,unsigned base,unsigned slot,bool selected){
 if(a[occ]!=b[occ] || (selected && !(a[occ]&(1u<<slot))))return false;
 for(unsigned i=0;i<6;++i){if(selected&&i==slot)continue;unsigned p=base+80*i;if(!std::equal(a.begin()+p,a.begin()+p+80,b.begin()+p))return false;}
 return true;
}
inline bool allowed(unsigned scope,unsigned mask,const b1::Eep& e0,const b1::Eep& e,const b1::Note& n0,const b1::Note& n){
 if(scope<15||scope>=27)return false;
 unsigned dev=(scope-15)/6,slot=(scope-15)%6;
 if(!slot||mask>3||!(mask&(1u<<dev)))return false;
 return records(e0,e,17,32,slot,dev==0)&&records(n0,n,0x6f1,0x720,slot,dev==1);
}
}
