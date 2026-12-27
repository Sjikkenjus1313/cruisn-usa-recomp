
    E9_STEP_10_23_0()
    E9_STEP_10_23_1()
    E9_STEP_10_23_2()
    const uint32_t old=(uint32_t)MEM_W(0,0x80132764u);
    stage81_require(old<64u,"lock nesting");
    E9_STEP_10_23_3()
    stage81_require((uint32_t)MEM_W(0,0x80132764u)==old+1u,"lock increment");
    ++stage81_locks;

