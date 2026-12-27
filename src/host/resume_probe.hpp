#include "bindings49.h"
#pragma once
#include "recomp.h"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <array>
// Included once in funcs_1.cpp; both hooks run on the original guest execution thread.
namespace resume99q {
static bool prompted=false, loading=false, loaded=false;
static unsigned expected=0, ticks=0;
[[noreturn]] static void fail(const char* why){std::fprintf(stderr,"[Stage99V Refuse] resume %s\n",why);std::fflush(stderr);std::abort();}
static uint8_t saved_field(){
 auto* f=std::fopen("stage99v/reloaded_note.bin","rb"); if(!f)fail("missing reloaded note");
 std::array<unsigned char,2304> b{};size_t n=std::fread(b.data(),1,b.size(),f);int tail=std::fgetc(f);std::fclose(f);
 if(n!=b.size()||tail!=EOF||b[1776]!=3||!(b[0x74e]&8)||b[0x74e]>>4>13)fail("invalid saved course field");
 return b[0x74e];
}
}
static void stage99v_resume_prompt(uint8_t* rdram,const std::string& out){using namespace resume99q;
 if(prompted)return;
 auto field=saved_field(); expected=field>>4;
 if(uint32_t(MEM_W(0,E9_BIND_A1AA33A6A3F9519B6735))!=1||uint32_t(MEM_W(0,E9_BIND_7CAE5D7735F30181BA44))!=0||MEM_BU(0,E9_BIND_E3DD51DAF1C33EEBBA0C)!=field||uint32_t(MEM_W(0,E9_BIND_E0B34BF68B32D0019EE6))!=expected)fail("prompt does not match saved Controller Pak slot");
 prompted=true;std::printf("[Stage99V ResumePrompt] course=%u text=%s\n",expected,out.c_str());std::fflush(stdout);
}
static void stage99v_resume_begin(uint8_t* rdram,recomp_context* c){using namespace resume99q;
 if(!prompted||loading||loaded||!MEM_W(0,E9_BIND_12833A6228CBF8F82EDE)||uint32_t(MEM_W(0,E9_BIND_86E7F75C9CE5E82AD397))!=expected||uint32_t(c->r4)!=expected||uint32_t(MEM_W(0,E9_BIND_A1AA33A6A3F9519B6735))!=1||uint32_t(MEM_W(0,E9_BIND_7CAE5D7735F30181BA44))!=0)fail("original course selection did not resume saved slot (choose RESUME, not CANCEL)");
 loading=true;std::printf("[Stage99V ResumeLoad] original loader requested course=%u device=1 slot=0\n",expected);std::fflush(stdout);
}
static void stage99v_resume_loaded(){using namespace resume99q;if(!loading||loaded)fail("course loader completion");loaded=true;std::puts("[Stage99V ResumeLoadReturn] original loader returned");std::fflush(stdout);}
extern "C" void stage99v_resume_tick(uint8_t* rdram){using namespace resume99q;
 if(!v99::is(v99::Mode::resume)||!loaded)return;
 if(uint32_t(MEM_W(0,E9_BIND_10B33535E9768DD02711))!=2||uint32_t(MEM_W(0,E9_BIND_5E02368E400A736B2DE7))!=E9_BIND_AFADB085D287E095FC67)return;
 if(uint32_t(MEM_W(0,E9_BIND_86E7F75C9CE5E82AD397))!=expected)fail("race engine course differs from saved selection");
 if(++ticks==180){std::printf("[Stage99V ResumedRace] course=%u engine_ticks=%u\n",expected,ticks);std::puts("STAGE99V_LIVE_RESUMED_COURSE_PASS");std::fflush(stdout);std::exit(0);}
}
