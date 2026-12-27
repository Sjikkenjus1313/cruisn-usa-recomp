
    z3::dependency("func_8010C198",false,true,false,uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6),uint32_t(ctx->r7));
uint32_t pc=0x8010c198u; for(unsigned i=0;i<128;++i){ switch(pc){
case 0x8010c198u: { E9_STEP_10_29_0() pc=0x8010c19cu; break; }
case 0x8010c19cu: { E9_STEP_10_29_1() pc=0x8010c1a0u; break; }
case 0x8010c1a0u: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r3,0), 4, false); E9_STEP_10_29_2() pc=0x8010c1a4u; break; }
case 0x8010c1a4u: { E9_STEP_10_29_3() pc=0x8010c1a8u; break; }
case 0x8010c1a8u: { E9_STEP_10_29_4() pc=0x8010c1acu; break; }
case 0x8010c1acu: { E9_STEP_10_29_5() pc=0x8010c1b0u; break; }
case 0x8010c1b0u: { E9_STEP_10_29_6() pc=0x8010c1b4u; break; }
case 0x8010c1b4u: { E9_STEP_10_29_7() pc=0x8010c1b8u; break; }
case 0x8010c1b8u: { E9_STEP_10_29_8() pc=0x8010c1bcu; break; }
case 0x8010c1bcu: { E9_STEP_10_29_9() pc=0x8010c1c0u; break; }
case 0x8010c1c0u: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r4,0), 4, false); E9_STEP_10_29_10() pc=0x8010c1c4u; break; }
case 0x8010c1c4u: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r5,0), 4, false); E9_STEP_10_29_11() pc=0x8010c1c8u; break; }
case 0x8010c1c8u: { E9_STEP_10_29_12() pc=0x8010c1ccu; break; }
case 0x8010c1ccu: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r3,0), 4, true); E9_STEP_10_29_13() pc=0x8010c1d0u; break; }
case 0x8010c1d0u: { E9_STEP_10_29_14() pc=0x8010c1d4u; break; }
case 0x8010c1d4u: { E9_STEP_10_29_15() pc=0x8010c1d8u; break; }
case 0x8010c1d8u: { E9_STEP_10_29_16() pc=0x8010c1dcu; break; }
case 0x8010c1dcu: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r4,0), 4, true); E9_STEP_10_29_17() pc=0x8010c1e0u; break; }
case 0x8010c1e0u: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r5,0), 4, true); E9_STEP_10_29_18() pc=0x8010c1e4u; break; }
case 0x8010c1e4u: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r3,0), 4, true); E9_STEP_10_29_19() pc=0x8010c1e8u; break; }
case 0x8010c1e8u: { E9_STEP_10_29_20() pc=0x8010c1ecu; break; }
case 0x8010c1ecu: { stage83_mem(rdram, (uint32_t)ADD32(ctx->r12,10076), 4, false); E9_STEP_10_29_21() E9_STEP_10_29_22() return; }
default: stage83_fail(pc,0);}} stage83_fail(pc,0);
