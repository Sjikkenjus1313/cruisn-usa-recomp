
    E9_STEP_10_44_0()
    E9_STEP_10_44_1()
    E9_STEP_10_44_2()
    const uint32_t src=(uint32_t)ctx->r4, len=(uint32_t)ctx->r5, dst=(uint32_t)MEM_W(0,0x801327B4u), flags=(uint32_t)ctx->r14;
    stage81_require((uint32_t)MEM_W(0,0x80132764u)>0u && len<=0x2000u && src>=0x80000000u && src<=0x80400000u-len && dst>=0x80149710u && dst<=0x8014B710u,"payload source/destination/lock");
    // Preserve original overflow behavior; its continuation never copies beyond the buffer.
    const bool copy=flags==0u && len<=0x8014B710u-dst;
    unsigned char saved[0x2000];
    if(copy) for(uint32_t i=0;i<len;++i)saved[i]=(unsigned char)MEM_BU(i,src);
    E9_STEP_10_44_3()
    if(copy) {stage81_require((uint32_t)MEM_W(0,0x801327B4u)==dst+len,"payload cursor");for(uint32_t i=0;i<len;++i)stage81_require((unsigned char)MEM_BU(i,dst)==saved[i],"payload exact copy");++stage81_payloads;
      if(stage81_payloads<=16u){std::printf("[AudioStage81 Payload] n=%u bytes=%u dst=%08x first=%02x exact=PASS\n",stage81_payloads,len,dst,len?saved[0]:0);std::fflush(stdout);}}

