
    z3::dependency("static_3_8012CCD0",true,true,false,uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6),uint32_t(ctx->r7));
    z2::entry("static_3_8012CCD0",rdram,ctx);
    // Startup-only CP0/MI critical-section model. Not full interrupt emulation.
    // No guest MI MMIO writes, no host interrupt changes, no event injection.
    static unsigned calls=0;
    const uint32_t arg=(uint32_t)ctx->r4;
    const uint32_t prior_mask=(calls==0 ? 0x00010001u : 1u);
    const uint32_t required=(calls==0 ? 1u : 0x00010001u);
    if (calls>=2 || arg!=required || (uint32_t)MEM_W(0,0x80132694u)!=0u ||
        (uint32_t)MEM_W(0,0x8013AD40u)!=0x80149364u ||
        (uint16_t)MEM_H(0,0x8013BC90u)!=0x0555u ||
        (uint16_t)MEM_H(2,0x8013BC90u)!=0x0556u) {
        std::fprintf(stderr,"[AudioStage76 Refuse] interrupt model input calls=%u arg=%08x\n",calls,arg);
        std::fflush(stderr); std::abort();
    }
    ++calls;
    ctx->r2=S32(prior_mask);
    std::printf("[AudioStage76 InterruptModel] call=%u arg=%08x previous=%08x MI_command=%04x modeled=1\n",calls,arg,prior_mask,calls==1?0x0555u:0x0556u);
    std::fflush(stdout);
