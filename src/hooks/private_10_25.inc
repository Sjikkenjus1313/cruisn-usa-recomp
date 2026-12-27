
    E9_STEP_10_25_0()
    E9_STEP_10_25_1()
    E9_STEP_10_25_2()
    const uint32_t old=(uint32_t)MEM_W(0,0x80132764u);
    stage81_require(old>0u && old<=64u,"unlock nesting");
    E9_STEP_10_25_3()
    stage81_require((uint32_t)MEM_W(0,0x80132764u)==old-1u,"unlock decrement");
    ++stage81_unlocks;
    if(stage81_unlocks<=16u) {std::printf("[AudioStage81 Commit] n=%u lock=%u opcount=%u payload_cursor=%08x payloads=%u first_op=%02x\n",stage81_unlocks,(uint32_t)MEM_W(0,0x80132764u),(uint32_t)MEM_W(0,0x801327ACu),(uint32_t)MEM_W(0,0x801327B4u),stage81_payloads,(unsigned)MEM_BU(0,0x8014B710u));std::fflush(stdout);}

