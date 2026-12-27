#include "bindings49.h"
#pragma once
// Single-bank note service. Strict validated images; no automatic repair.
#include "pak_store.hpp"
#include <algorithm>
#include <vector>
namespace pak99 {
constexpr unsigned page_size=256, first_page=5, end_page=128, note_count=16;
constexpr unsigned inode=256, mirror=512, directory=768;
inline unsigned be16(const Image& x,unsigned p){return (unsigned(x[p])<<8)|x[p+1];}
inline uint32_t be32(const Image& x,unsigned p){return (uint32_t(be16(x,p))<<16)|be16(x,p+2);}
inline void put16(Image& x,unsigned p,unsigned n){x[p]=n>>8;x[p+1]=n;}
inline void put32(Image& x,unsigned p,uint32_t n){put16(x,p,n>>16);put16(x,p+2,n);}
inline unsigned dir(unsigned i){return directory+32*i;}
inline bool occupied(const Image& x,unsigned i){return be32(x,dir(i))!=0 && be16(x,dir(i)+4)!=0;}
inline unsigned link(const Image& x,unsigned p){return be16(x,inode+2*p);}
inline void set_link(Image& x,unsigned p,unsigned n){put16(x,inode+2*p,n);}
inline unsigned checksum(const Image& x){unsigned s=0;for(unsigned p=inode+10;p<inode+256;++p)s+=x[p];return s&255;}
inline void seal(Image& x){x[inode+1]=checksum(x);std::copy_n(x.begin()+inode,256,x.begin()+mirror);}
struct Key {uint16_t company;uint32_t game;std::array<uint8_t,16> name{};std::array<uint8_t,4> ext{};};
struct Stats{unsigned pages=0,notes=0;};
inline std::vector<unsigned> chain(const Image& x,unsigned slot){
 require(slot<note_count&&occupied(x,slot),"invalid note");std::vector<unsigned> pages;std::array<bool,128> seen{};unsigned p=be16(x,dir(slot)+6);
 while(p!=1){require(p>=first_page&&p<end_page&&!seen[p],"bad or cyclic chain");seen[p]=true;pages.push_back(p);p=link(x,p);}
 require(!pages.empty(),"empty allocated chain");return pages;
}
inline bool equal_key(const Image& x,unsigned i,const Key& k,bool name=true,bool ext=true){unsigned p=dir(i);return occupied(x,i)&&be32(x,p)==k.game&&be16(x,p+4)==k.company&&(!name||std::equal(k.name.begin(),k.name.end(),x.begin()+p+16))&&(!ext||std::equal(k.ext.begin(),k.ext.end(),x.begin()+p+12));}
inline Stats validate(const Image& x){
 // Match our prepared single-bank ID format. Never repair inconsistent metadata.
 require(x[56]==0&&x[57]==1&&x[58]==1&&x[59]==0,"unsupported ID");unsigned sum=0,inv=0;for(unsigned p=32;p<60;p+=2){unsigned w=be16(x,p);sum+=w;inv+=w^65535u;}
 require(be16(x,60)==(sum&65535)&&be16(x,62)==(inv&65535),"ID checksum");for(unsigned p:{96u,128u,192u})require(std::equal(x.begin()+32,x.begin()+64,x.begin()+p),"ID copies differ");
 require(x[inode]==0&&x[inode+1]==checksum(x)&&std::equal(x.begin()+inode,x.begin()+inode+256,x.begin()+mirror),"invalid inode copies/checksum");
 std::array<bool,128> used{};Stats s;for(unsigned i=0;i<note_count;++i){unsigned d=dir(i);bool g=be32(x,d)!=0,c=be16(x,d+4)!=0;require(g==c,"partial note identity");if(!g){require(std::all_of(x.begin()+d,x.begin()+d+32,[](uint8_t b){return b==0;}),"noncanonical empty note");continue;}++s.notes;for(unsigned p:chain(x,i)){require(!used[p],"crosslinked note");used[p]=true;}for(unsigned j=0;j<i;++j){if(!occupied(x,j))continue;require(!std::equal(x.begin()+d,x.begin()+d+6,x.begin()+dir(j))||!std::equal(x.begin()+d+12,x.begin()+d+32,x.begin()+dir(j)+12),"duplicate note identity");}}
 for(unsigned p=first_page;p<end_page;++p){if(!used[p]){require(link(x,p)==3,"orphaned page");++s.pages;}}
 return s;
}
class Notes {
 Store& store_;
public:
 explicit Notes(Store& s):store_(s){validate(s.snapshot());}
 Stats stats(){return validate(store_.snapshot());}
 int find(const Key& k,int& slot,bool name=true,bool ext=true){auto x=store_.snapshot();validate(x);slot=-1;if((k.company==0)!=(k.game==0))return 5;for(unsigned i=0;i<note_count;++i){if(k.company==0?!occupied(x,i):equal_key(x,i,k,name,ext)){slot=i;return 0;}}return 5;}
 int allocate(const Key& k,unsigned bytes,int& slot){slot=-1;if(!k.company||!k.game||!bytes||bytes>123*256)return 5;int candidate=-1;int rc=store_.edit([&](Image& x){auto s=validate(x);for(unsigned i=0;i<note_count;++i)if(equal_key(x,i,k)){candidate=i;return 9;}unsigned count=(bytes+255)/256;if(count>s.pages)return 7;if(s.notes==note_count)return 8;unsigned i=0;while(occupied(x,i))++i;std::vector<unsigned> free;for(unsigned p=first_page;p<end_page&&free.size()<count;++p)if(link(x,p)==3)free.push_back(p);for(unsigned j=0;j<free.size();++j){unsigned p=free[j];set_link(x,p,j+1<free.size()?free[j+1]:1);std::fill_n(x.begin()+p*256,256,0);}unsigned d=dir(i);put32(x,d,k.game);put16(x,d+4,k.company);put16(x,d+6,free[0]);std::copy(k.ext.begin(),k.ext.end(),x.begin()+d+12);std::copy(k.name.begin(),k.name.end(),x.begin()+d+16);seal(x);validate(x);candidate=i;return 0;});if(rc==0||rc==9)slot=candidate;return rc;}
 int transfer(int slot,unsigned off,unsigned len,uint8_t* ram,size_t capacity,uint32_t addr,bool write){if(slot<0||slot>=16||!len||len%32||off%32||!ram||capacity<ram_size||addr<E9_BIND_AE056E11E2EC996FFA95||uint64_t(addr)+len>E9_BIND_5008BAA58F96EA4A5F79)return 5;auto op=[&](Image& x){validate(x);if(!occupied(x,slot))return 5;auto pages=chain(x,slot);if(uint64_t(off)+len>pages.size()*256ull)return 5;if(!write&&!(x[dir(slot)+8]&2))return 6;for(unsigned i=0;i<len;++i){unsigned pos=off+i,p=pages[pos/256]*256+pos%256, r=((addr-E9_BIND_AE056E11E2EC996FFA95)+i)^3u;if(write)x[p]=ram[r];else ram[r]=x[p];}if(write)x[dir(slot)+8]|=2;return 0;};if(write)return store_.edit(op);auto x=store_.snapshot();return op(x);}
};
}
