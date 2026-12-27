    extern bool stage84_active,stage85_rendering;
    if(stage84_active && stage85_rendering && (uint32_t)MEM_W(0,0x8013a440u)==0u){
        const uint32_t sp=(uint32_t)ctx->r29;
        auto refuse91=[](const char* why){std::fprintf(stderr,"[AudioStage91 Refuse] DMA %s\n",why);std::fflush(stderr);std::abort();};
        if(sp<0x8013c000u||sp>0x8013c860u-0x1cu)refuse91("stack");
        const uint32_t rom=(uint32_t)ctx->r7,dst=(uint32_t)MEM_W(0x10,sp),size=(uint32_t)MEM_W(0x14,sp),queue=(uint32_t)MEM_W(0x18,sp);
        const uint32_t idx=(uint32_t)MEM_W(0,0x80132684u),messages=(uint32_t)MEM_W(0,0x801493f0u);
        // Validate actual DMA arguments against the live cache record, not a fixed ROM sample.
        if((uint32_t)ctx->r5!=1u||(uint32_t)ctx->r6!=0u||size!=2048u||queue!=0x801493d8u||!idx||idx>80u||messages!=0x803e19d0u||(uint32_t)ctx->r4!=messages+(idx-1u)*20u||dst<0x803bf1e0u||dst>=0x803d31e0u||(dst-0x803bf1e0u)%2048u||rom<0x5d2bd0u||rom>=0x72ad50u||(rom&1u)){std::fprintf(stderr,"[Stage91 DMAArgs] sp=%08x io=%08x priority=%08x dir=%08x rom=%08x dst=%08x size=%u queue=%08x index=%u messages=%08x\n",sp,(uint32_t)ctx->r4,(uint32_t)ctx->r5,(uint32_t)ctx->r6,rom,dst,size,queue,idx,messages);refuse91("argument contract");}
        const uint32_t rec=0x803beec0u+20u*((dst-0x803bf1e0u)/2048u);
        if((uint32_t)MEM_W(0x10,rec)!=dst||(uint32_t)MEM_W(8,rec)!=rom)refuse91("cache record mismatch");
        // Start stays in sample bank; original fixed-size PI read may cross its end.
        // Pinned ROM was checked to contain the entire possible read-ahead.
        if(rom>0x72ad50u-size){
            static unsigned tail_reads=0;
            if(++tail_reads<=8u||tail_reads%60u==0u)std::printf("[Stage92B V13 DMATail] rom=%08x end=%08x beyond=%u reads=%u\n",rom,rom+size,rom+size-0x72ad50u,tail_reads);
        }
        unsigned char raw[2048];FILE* f=std::fopen("cruisn.z64","rb");if(!f)refuse91("ROM open");
        bool ok=std::fseek(f,rom,SEEK_SET)==0&&std::fread(raw,1,size,f)==size;std::fclose(f);if(!ok)refuse91("ROM read");
        unsigned nz=0;for(unsigned i=0;i<size;i++){rdram[((dst&0x1fffffffu)+i)^3u]=raw[i];nz+=raw[i]!=0;}
        std::printf("[AudioStage91 DMA] rom=%08x ram=%08x bytes=%u nonzero=%u record=%08x request=%u\n",rom,dst,size,nz,rec,idx);std::fflush(stdout);
        ctx->r2=0;return; // synchronous diagnostic read; no fake PI completion event
    }
