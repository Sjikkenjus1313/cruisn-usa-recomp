// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include "recomp.h"

extern "C" {
    bool audio8_active();
    void audio8_pause(uint8_t *memory);
    void audio8_dma(uint8_t *memory, uint32_t address, uint32_t length);
    void audio8_queue_init(uint8_t *memory, recomp_context *cpu);
    void audio8_queue_send(uint8_t *memory, recomp_context *cpu);
    void audio8_queue_recv(uint8_t *memory, recomp_context *cpu);
}
