
    const uint32_t track=(uint32_t)ctx->r4,sp=(uint32_t)ctx->r29;
    const uint32_t tr=(uint32_t)MEM_W(0,0x801328a8u);
    if(!stage84_active||tr!=0x803f3b18u||track<tr||track-tr>=34u*80u||(track-tr)%80u){std::fprintf(stderr,"[AudioStage87 Refuse] voice entry track=%08x\n",track);std::abort();}
    const unsigned before=(unsigned)MEM_BU(0x11,track);
    const unsigned call=++stage87v2_alloc_calls;
    std::printf("[AudioStage87V2 VoiceEnter] n=%u track=%08x before=%u patch=%08x wave=%08x note=%u\n",call,track,before,(uint32_t)ctx->r5,(uint32_t)ctx->r6,(uint32_t)ctx->r7);std::fflush(stdout);
    E9_STEP_11_36_0()
    E9_STEP_11_36_1()
    E9_STEP_11_36_2()
    stage87v2_mem(rdram, (uint32_t)ADD32(ctx->r11,-17936), 4, false); E9_STEP_11_36_3()
    stage87v2_mem(rdram, (uint32_t)ADD32(ctx->r1,-17112), 4, true); E9_STEP_11_36_4()
    E9_STEP_11_36_5()
    if((uint32_t)ctx->r29!=sp){std::fprintf(stderr,"[AudioStage87 Refuse] voice allocator stack\n");std::abort();}
    std::printf("[AudioStage87V2 VoiceReturn] n=%u before=%u after=%u\n",call,before,(unsigned)MEM_BU(0x11,track));std::fflush(stdout);
