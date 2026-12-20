#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace chrono::security {
    using Digest = std::array<std::uint8_t, 32>;
    using Salt = std::array<std::uint8_t, 16>;
    // Standard PBKDF2-HMAC-SHA256, one 32-byte output block.
    // Local course-project authentication only; not an audited crypto library.
    Digest pbkdf2Sha256(std::string_view password, std::string_view salt, unsigned iterations);
    bool randomSalt(Salt &salt) noexcept;
}
