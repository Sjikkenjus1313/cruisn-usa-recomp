
    if (cusa25_mode()==2) {
        // Original two ROM words verified by Stage78 launcher.
        E9_STEP_11_46_0()
        E9_STEP_11_46_1()
        const uint32_t refs=(uint32_t)ctx->r2;
        if ((refs<1u || refs>2u) || (uint32_t)MEM_W(0,0x8014BD88u)!=0x801494F0u) {
            std::fprintf(stderr,"[AudioStage78 Refuse] reader release refs=%u reader=%08x\n",refs,(uint32_t)MEM_W(0,0x8014BD88u)); std::fflush(stderr); std::abort();
        }
        E9_STEP_11_46_2()
        if ((uint32_t)MEM_W(0,0x8014BD7Cu)!=refs-1u) std::abort();
        if(refs==1u && (uint32_t)MEM_W(0,0x8014BD90u)==0u) std::printf("[AudioStage78 Release] original reader refcount 1->0 PASS\n"); else std::printf("[AudioStage79 Release] original reader refcount %u->%u PASS\n",refs,refs-1u); std::fflush(stdout);
        return;
    }
    cusa23_entry(2, "801104E8", (uint32_t)ctx->r4, (uint32_t)ctx->r5, (uint32_t)ctx->r6, (uint32_t)ctx->r7); // CRUISN_AUDIO_STAGE23_RESOURCE_REGISTRATION_AUDIT_V1

    ctx->r2 = 0;
    return;
