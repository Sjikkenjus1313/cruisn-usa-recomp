
    cusa23_entry(1, "80110478", (uint32_t)ctx->r4, (uint32_t)ctx->r5, (uint32_t)ctx->r6, (uint32_t)ctx->r7); // CRUISN_AUDIO_STAGE23_RESOURCE_REGISTRATION_AUDIT_V1
    const int cusa25 = cusa25_mode(); // CRUISN_AUDIO_STAGE25_ENTRY_RECOVERY_V1
    cusa25_entry(0, "80110478", cusa25, (std::uint32_t)ctx->r4, (std::uint32_t)ctx->r5);
    if (cusa25 == 2) {
    // 0x80110478: lui   $v1,0x8015
    E9_STEP_11_44_0()
    // 0x8011047C: addiu $v1,$v1,-0x4284
    E9_STEP_11_44_1()
    // 0x80110480: lw    $t6,0($v1)
    E9_STEP_11_44_2()
    E9_STEP_11_44_3()
        return;
    }

    ctx->r2 = 0;
    return;
