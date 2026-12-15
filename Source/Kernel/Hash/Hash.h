#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Rvelent {

    /**
     * @brief Deterministic non-cryptographic 64-bit hashing utilities (FNV-1a; xxHash-ready).
     */
    class Hash {
    public:
        static constexpr uint64_t kOffsetBasis = 14695981039346656037ULL;
        static constexpr uint64_t kPrime = 1099511628211ULL;

        static constexpr uint64_t Bytes(const void* data, size_t size, uint64_t seed = kOffsetBasis) {
            const auto* bytes = static_cast<const uint8_t*>(data);
            uint64_t h = seed;
            for (size_t i = 0; i < size; ++i) {
                h ^= bytes[i];
                h *= kPrime;
            }
            return h;
        }

        static constexpr uint64_t String(std::string_view text, uint64_t seed = kOffsetBasis) {
            uint64_t h = seed;
            for (unsigned char ch : text) {
                h ^= ch;
                h *= kPrime;
            }
            return h;
        }
    };

}
