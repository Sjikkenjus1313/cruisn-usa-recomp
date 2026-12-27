#include "stage99v_mode.hpp"
extern "C" bool stage99v_create_ack(uint8_t*);
extern "C" bool stage99v_consume_sync();
extern "C" bool stage99v_slot_ack(uint8_t*);
extern "C" bool stage99yc5_final_wait_pending();
static inline bool sync_handled44(uint8_t* rdram, recomp_context* ctx) {
    const char* postrace_sync_disable = ::getenv("CRUISN_POSTRACE_SYNC_DISABLE");
    const bool postrace_sync_enabled = !(postrace_sync_disable &&
        postrace_sync_disable[0] == '1' && postrace_sync_disable[1] == '\0');
    const uint32_t postrace_sync_callback = (uint32_t)MEM_W(0, (int32_t)0x8014C6C0u);
    const uint32_t postrace_sync_overlay = (uint32_t)MEM_W(0, (int32_t)0x8014C6CCu);
    const uint32_t postrace_sync_flag = (uint32_t)MEM_W(0, (int32_t)0x8014E278u);
    const bool postrace_sync_target =
        (postrace_sync_callback == 0x80026F7Cu) && (postrace_sync_overlay == 3u) &&
        ((uint32_t)ctx->r4 == 5u) && ((uint32_t)ctx->r5 == 0x80146620u) &&
        (postrace_sync_flag == 0u);
    if (postrace_sync_overlay == 3u && ::getenv("CRUISN_POSTRACE_SYNC_TRACE")) {
        ::printf("[PostraceSync] frame=%u cb=0x%08X seg=%u msg=%u queue=0x%08X flag=%u target=%d enabled=%d\n",
            (unsigned)(uint32_t)MEM_W(0, (int32_t)0x80147698u),
            (unsigned)postrace_sync_callback, (unsigned)postrace_sync_overlay,
            (unsigned)(uint32_t)ctx->r4, (unsigned)(uint32_t)ctx->r5,
            (unsigned)postrace_sync_flag, (int)postrace_sync_target, (int)postrace_sync_enabled);
        ::fflush(stdout);
    }
    // Same synchronous worker acknowledgment as the proven postrace path,
    // only once after all 64 EEPROM blocks have actually been read.
    // Only the original, previously validated final-tour transaction is eligible.
    // Acknowledge through the SAME full EEPROM/card verification as race saves.
    const bool final_scope = stage99yc5_final_wait_pending();
    bool final_sync_target = false;
    if(final_scope){
        if(!v99::continuous() || postrace_sync_callback!=0x8003004cu || postrace_sync_overlay!=3u ||
           (uint32_t)ctx->r4!=5u || (uint32_t)ctx->r5!=0x80146620u || postrace_sync_flag!=0u ||
           MEM_W(0,0x80049190u)!=9 || MEM_W(0,0x80150598u)!=1 || MEM_W(0,0x80150594u)!=0 ||
           !stage99v_slot_ack(rdram)){
            std::fprintf(stderr,"[Stage99YC5 Refuse] invalid final-tour worker wait\n");std::fflush(stderr);std::abort();
        }
        final_sync_target=true;
        std::puts("[Stage99YC5 FinalWorkerAck] original payload verified; scoped worker wait acknowledged");std::fflush(stdout);
    }
    const bool menu_sync_target = !final_scope && postrace_sync_overlay == 3u &&
        (uint32_t)ctx->r4==5u && (uint32_t)ctx->r5==0x80146620u &&
        postrace_sync_flag==0u && stage99v_consume_sync();
    if(menu_sync_target){::printf("[Stage99V MenuSync] completed scoped storage queries; synchronous acknowledgment\n");::fflush(stdout);}
    const bool slot_context=postrace_sync_overlay==3u && (postrace_sync_callback==0x80035db0u||postrace_sync_callback==0x80035d90u||postrace_sync_callback==0x800312fcu) && (uint32_t)ctx->r4==5u && (uint32_t)ctx->r5==0x80146620u && postrace_sync_flag==0u;
    const bool slot_sync_target=(slot_context || (postrace_sync_enabled && postrace_sync_target)) && stage99v_slot_ack(rdram);
    if(slot_context && postrace_sync_callback!=0x800312fcu && !slot_sync_target && !menu_sync_target){
        std::fprintf(stderr,"[Stage99V Refuse] unclassified slot worker wait cb=%08x mask=%08x continuation=%08x\n",postrace_sync_callback,(unsigned)MEM_W(0,0x80049bfcu),(unsigned)MEM_W(0,0x80049c04u));std::fflush(stderr);std::abort();
    }
    const bool creation_sync_target=v99::is(v99::Mode::create)&&postrace_sync_overlay==3u && postrace_sync_callback==0x8003f9ccu && (uint32_t)ctx->r4==5u && (uint32_t)ctx->r5==0x80146620u && postrace_sync_flag==0u && stage99v_create_ack(rdram);
    if ((postrace_sync_enabled && postrace_sync_target) || menu_sync_target || slot_sync_target || creation_sync_target || final_sync_target) {
        // Preserve the wait function's initial acknowledgement write and
        // return registers; do not fabricate game results or worker output.
        // The missing worker operation itself is still not emulated.
        MEM_W(0, (int32_t)0x8014E27Cu) = 0;
        ctx->r2 = (int32_t)0x8014E278u;
        ctx->r1 = (int32_t)0x80150000u;
        if (::getenv("CRUISN_POSTRACE_SYNC_TRACE")) {
            ::printf("[PostraceSync] COMPAT: acknowledged missing worker wait at frame=%u\n",
                (unsigned)(uint32_t)MEM_W(0, (int32_t)0x80147698u));
            ::fflush(stdout);
        }
    } else {
        return false;
    }
    return true;
}