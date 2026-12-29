#pragma once
// Dice for everything that is made from a number: contracts and worlds. The standard library's
// distributions differ between compilers; these do not.
#include <cstdint>

namespace rats {
    inline uint32_t scramble(uint32_t x) {
        x += 0x9E3779B9u;
        x = (x ^ (x >> 16)) * 0x85EBCA6Bu;
        x = (x ^ (x >> 13)) * 0xC2B2AE35u;
        return x ^ (x >> 16);
    }

    struct Dice {
        uint32_t state;
        int roll(int sides) { state = scramble(state); return int(state % uint32_t(sides)); }
        bool chance(int percent) { return roll(100) < percent; }
    };
}
