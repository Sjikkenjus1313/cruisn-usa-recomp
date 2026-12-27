#pragma once
#include "stage99z6b1_checks.hpp"
namespace z7b2a {
template<class T> inline bool records(const T& a,const T& b,unsigned occ,unsigned base,unsigned slot,bool creating){
 if(creating){unsigned bit=1u<<slot;if((a[occ]&bit)||b[occ]!=(a[occ]|bit))return false;}
 else if(a[occ]!=b[occ])return false;
 for(unsigned i=0;i<6;++i){if(creating&&i==slot)continue;auto p=base+80*i;if(!std::equal(a.begin()+p,a.begin()+p+80,b.begin()+p))return false;}
 return true;
}
inline bool allowed(unsigned scope,unsigned mask,const b1::Eep& e0,const b1::Eep& e,const b1::Note& n0,const b1::Note& n){
 if(scope<3||scope>=15)return false;
 unsigned dev=(scope-3)/6,slot=(scope-3)%6;if(!slot||slot>=6||dev>=2)return false;
 if(mask!=0&&mask!=(1u<<dev))return false;
 if(!mask&&!( (dev?n0[0x6f1]:e0[17]) & (1u<<slot)))return false;
 return records(e0,e,17,32,slot,mask==1)&&records(n0,n,0x6f1,0x720,slot,mask==2);
}
}
