# SPDX-License-Identifier: GPL-2.0-or-later
from engine51 import render
def bootstrap(rows):
 pc,name=rows[393]
 if name!=b'func_'+pc:raise ValueError('validator')
 headers=['bindings47.inc']+['vm20_%s.inc'%i for i in (17,21,33,36)]+['recomp.h','funcs.h']
 return '\n'.join('#include "'+n+'"' for n in headers)+render(r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" void cusa29_run_replay(uint8_t*);
extern "C" void cusa28_rehearse_reader(uint8_t*);
extern "C" void cusa27_shadow_boot(uint8_t*);
extern "C" uint32_t cusa29_authentic_validate_on_clone(uint8_t *image,uint32_t id) {
    recomp_context cpu{};
    cpu.r29=int32_t(GUEST_U_0+(4u<<20)-24576);
    cpu.r4=int32_t(id);
    @VALIDATE@(image,&cpu);
    return uint32_t(cpu.r2);
}
static int cusa25_mode() {
    const auto setting=std::getenv("CRUISN_AUDIO_STAGE25");
    if (!setting) return 0;
    if (!std::strcmp(setting,"trace")) return 1;
    return !std::strcmp(setting,"recover") ? 2 : 0;
}
static void cusa25_entry(unsigned code,const char* label,int mode,uint32_t first,uint32_t second) {
    if (!mode || code>=3) return;
    static uint32_t calls[3]{};
    const auto seen=++calls[code];
    if (seen<=16 || (seen<=32768 && !(seen&(seen-1)))) {
        std::printf("[AudioStage25] entry=%s n=%u mode=%s a0=%08X a1=%08X\n",
                    label,seen,mode==2?"recover":"trace",first,second);
        std::fflush(stdout);
    }
}
static bool cusa23_on() {
    static const bool enabled=[]{
        const auto setting=std::getenv("CRUISN_AUDIO_STAGE23");
        return setting && !std::strcmp(setting,"registration");
    }();
    return enabled;
}
static void cusa23_entry(int lane,const char* label,uint32_t a,uint32_t b,uint32_t c,uint32_t d) {
    if (!cusa23_on() || lane<0 || lane>=8) return;
    static uint32_t calls[8]{};
    const auto seen=++calls[lane];
    if(seen<=12 || (seen<=32768 && !(seen&(seen-1)))) {
        std::printf("[AudioStage23 Entry] fn=%s n=%u a0=%08X a1=%08X a2=%08X a3=%08X\n",
                    label,seen,a,b,c,d);
        std::fflush(stdout);
    }
}
#include "../../audio8_hooks.h"
#include <unordered_map>
static int audio11_mode() {
    static int value=[]{
        const auto setting=std::getenv("CRUISN_AUDIO_STAGE11");
        if(setting && !std::strcmp(setting,"heap")) return 1;
        if(setting && !std::strcmp(setting,"bootstrap")) return 2;
        return 0;
    }();
    return audio8_active()?value:0;
}
static unsigned stage77_callback_count;
''',VALIDATE=name.decode())
