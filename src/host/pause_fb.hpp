#include "bindings49.h"
#pragma once
#include <cstdint>
// Resolve a presented framebuffer using the original three-entry VI table.
// Accept only direct mapped KSEG0/KSEG1 addresses within the 8 MiB guest RAM.
static inline int yb_resolve(int32_t guest, uint32_t presented, const uint32_t (&table)[3]) {
    if(presented<0x00100000u || presented>0x00800000u-320u*240u*2u) return -1;
    int match=-1;
    for(int i=0;i<3;++i){
        const uint32_t a=table[i];
        if((a>=E9_BIND_AE056E11E2EC996FFA95 && a<0xc0000000u) && (a&0x1fffffffu)==presented){
            if(match!=-1)return -1;
            match=i;
        }
    }
    return match>=0 && (guest==-1 || guest==match) ? match : -1;
}
