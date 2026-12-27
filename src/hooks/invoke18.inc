    const uint32_t sp=(uint32_t)ctx->r29;
    const unsigned call=++stage87v3_calls;
    if(call<=128u){std::printf("[AudioStage87V3 ControlEnter] n=%u entry=%08x a0=%08x a1=%08x a2=%08x a3=%08x\n",call,(uint32_t)GUEST_ENTRY,(uint32_t)ctx->r4,(uint32_t)ctx->r5,(uint32_t)ctx->r6,(uint32_t)ctx->r7);std::fflush(stdout);}
    stage87v3_exec(rdram,ctx,GUEST_ENTRY);
    if((uint32_t)ctx->r29!=sp)stage87v3_fail(GUEST_ENTRY,sp);
    if(call<=128u){std::printf("[AudioStage87V3 ControlReturn] n=%u entry=%08x stack=PASS\n",call,(uint32_t)GUEST_ENTRY);std::fflush(stdout);}