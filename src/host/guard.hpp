// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>

constexpr bool yc3_stack(uint32_t address) {
    constexpr uint32_t span = 4u << 20;
    const auto segment = address >> 29;
    const auto position = address & ((1u << 29) - 1);
    return (segment == 4 || segment == 5) && position % 4 == 0 && position <= span - 8;
}
constexpr bool yc3_words(uint32_t one, uint32_t two, uint32_t ret, uint32_t delay) {
    constexpr auto store_arg = [](unsigned arg) {
        return (43u << 26) | (29u << 21) | ((4u + arg) << 16) | (4u * arg);
    };
    return !delay && ret == ((31u << 21) | 8u) && one == store_arg(0) && two == store_arg(1);
}
constexpr int yc3_limit(const char *text) {
    constexpr int minimum = 12000;
    if (text == nullptr) return minimum;
    if (*text == 0) return -1;
    int limit = 0;
    while (*text) {
        unsigned digit = unsigned(*text++) - unsigned('0');
        if (digit > 9 || limit > (120000 - int(digit)) / 10) return -1;
        limit = limit * 10 + int(digit);
    }
    return limit && limit < minimum ? -1 : limit;
}
constexpr bool yc3_reached(unsigned elapsed, unsigned cap) {
    return cap && cap <= elapsed;
}
