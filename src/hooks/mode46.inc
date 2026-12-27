    const char* m = std::getenv("CRUISN_AUDIO_STAGE31");
    if (!m || std::strcmp(m, "recover-entries") != 0) { ctx->r2=0; return; }