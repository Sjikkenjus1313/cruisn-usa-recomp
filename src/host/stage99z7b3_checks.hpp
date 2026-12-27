#pragma once
#include "stage99z7b2b_checks.hpp"
namespace z7b3 {
template<class T> inline bool cleared(const T& a,const T& b,unsigned occ,unsigned base,unsigned idx,bool target){
 unsigned bit=1u<<idx;
 if(target ? (!(a[occ]&bit)||b[occ]!=(a[occ]&~bit)) : a[occ]!=b[occ])return false;
 // The original delete path clears occupancy, not the underlying record.
 if(!std::equal(a.begin()+base,a.end(),b.begin()+base))return false;
 if(target)for(unsigned i=0;i<a.size();++i)if(i!=occ&&(i<12||i>=16)&&a[i]!=b[i])return false;
 return true;
}
inline bool allowed(unsigned scope,unsigned mask,const b1::Eep& e0,const b1::Eep& e,const b1::Note& n0,const b1::Note& n){
 if(scope<27||scope>=39)return false;
 unsigned dev=(scope-27)/6,idx=(scope-27)%6;
 return mask==(1u<<dev)&&cleared(e0,e,17,32,idx,dev==0)&&cleared(n0,n,0x6f1,0x720,idx,dev==1);
}
}
