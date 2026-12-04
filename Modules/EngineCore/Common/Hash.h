#pragma once
#include <cstddef>
#include <cstdint>

namespace Hash {
    inline constexpr uint64_t Fnv1a64Seed = 14695981039346656037ull;

    /** Pass a previous result as InSeed to hash several pieces as one. */
    inline uint64_t Fnv1a64(const void* InData, size_t InSize, uint64_t InSeed = Fnv1a64Seed) {
        const uint8_t* bytes = (const uint8_t*)InData;
        uint64_t hash = InSeed;
        for (size_t i = 0; i < InSize; i++) {
            hash ^= bytes[i];
            hash *= 1099511628211ull;
        }
        return hash;
    }
}
