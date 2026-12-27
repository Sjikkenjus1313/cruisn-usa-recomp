// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include "callback_config.h"

constexpr int yb2_kind(uint32_t branch, uint32_t slot) {
    constexpr uint32_t return_to_ra = (31u << 21) | 8u;
    constexpr uint32_t save_argument = (43u << 26) | (29u << 21) | (4u << 16);
    if (branch == return_to_ra) {
        if (!slot) return 0;
        if (slot == save_argument) return 1;
    }
    return -1;
}
constexpr bool yb2_context(bool running, uint32_t pc, uint32_t stack,
                           uint32_t origin, uint32_t cursor, uint32_t selected) {
    if (!running || pc != CALLBACK_ENTRY || origin != CALLBACK_POOL) return false;
    if (stack % 4 || stack < CALLBACK_LOW || stack > CALLBACK_HIGH) return false;
    if (selected != cursor || cursor < origin) return false;
    constexpr unsigned width = 80;
    const auto index = (cursor - origin) / width;
    return index < 34 && origin + width * index == cursor;
}
