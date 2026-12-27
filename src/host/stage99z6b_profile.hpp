#pragma once
// Fresh local profile bootstrap. Game records are produced by original guest code.
#include "pak_notes.hpp"
#include <filesystem>
namespace z6b {
namespace fs=std::filesystem;
inline constexpr const char* fresh_marker="Cruisn standalone Z6 fresh profile v1\n";
inline constexpr const char* card="stage99v/controller1.mpk";
inline constexpr const char* eep="stage99v/cruisn-us-v1.2.eep";
inline constexpr const char* capture="stage99v/guest_note.bin";
inline bool exists(const char* p){return fs::exists(fs::symlink_status(p));}
template<size_t N> inline std::array<uint8_t,N> read(const char* p){
 auto data=cusa100::read_exact(p,N);std::array<uint8_t,N> x{};std::copy(data.begin(),data.end(),x.begin());return x;
}
inline pak99::Image blank(){pak99::Image x{};x[57]=1;x[58]=1;unsigned sum=0,inv=0;
 for(unsigned p=32;p<60;p+=2){auto w=pak99::be16(x,p);sum+=w;inv+=w^65535u;}
 pak99::put16(x,60,sum);pak99::put16(x,62,inv);
 for(unsigned p:{96u,128u,192u})std::copy_n(x.begin()+32,32,x.begin()+p);
 for(unsigned p=5;p<128;++p)pak99::set_link(x,p,3);pak99::seal(x);auto st=pak99::validate(x);pak99::require(st.notes==0&&st.pages==123,"blank card");return x;
}
inline void publish(const char* path,const uint8_t* data,size_t n,bool replace,const char* directory){
 (void)directory; cusa100::publish(path,std::vector<uint8_t>(data,data+n),replace);
}
using Eep=std::array<uint8_t,512>;using Note=std::array<uint8_t,2304>;
inline void check_eep(const Eep& e){pak99::require(e[16]==3&&std::any_of(e.begin(),e.begin()+12,[](uint8_t b){return b!=0;}),"EEPROM version/signature");
 for(unsigned j=0;j<4;++j){unsigned sum=0;for(unsigned i=35-j;i<512;i+=4)sum+=e[i];pak99::require(e[12+j]==(sum&255),"EEPROM checksum");}}
inline void check_note(const Note& n){pak99::require(n[0x6f0]==3&&std::any_of(n.begin(),n.begin()+12,[](uint8_t b){return b!=0;}),"note version/signature");
 for(unsigned j=0;j<4;++j){unsigned sum=0;for(unsigned i=19-j;i<n.size();i+=4)sum+=n[i];pak99::require(n[12+j]==(sum&255),"note checksum");}}
inline void check_pair(const pak99::Image& x,const Eep& e,const Note& n){auto st=pak99::validate(x);pak99::require(st.notes==1&&st.pages==114&&pak99::occupied(x,0)&&(x[pak99::dir(0)+8]&2),"initialized note metadata");auto pages=pak99::chain(x,0);pak99::require(pages.size()==9,"note chain");check_eep(e);check_note(n);
 pak99::require(std::equal(e.begin(),e.begin()+12,n.begin()),"device signatures differ");
 for(unsigned i=0;i<n.size();++i)pak99::require(n[i]==x[pages[i/256]*256+i%256],"note capture mismatch");}
enum class State { new_card, empty_card, promote };
inline State inspect(){
 if(!exists(card)){pak99::require(!exists(eep)&&!exists(capture),"missing card in partial profile");return State::new_card;}
 auto x=read<32768>(card);auto st=pak99::validate(x);
 if(st.notes==0){pak99::require(x==blank()&&!exists(capture),"unexpected blank profile contents");if(exists(eep))check_eep(read<512>(eep));return State::empty_card;}
 pak99::require(exists(eep)&&exists(capture),"incomplete first-run creation; preserve files for audit");check_pair(x,read<512>(eep),read<2304>(capture));return State::promote;
}
inline void make_card(){auto x=blank();publish(card,x.data(),x.size(),false,"stage99v");}
}
