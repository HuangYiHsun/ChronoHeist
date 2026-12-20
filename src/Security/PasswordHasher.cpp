#include "Security/PasswordHasher.h"

#include <algorithm>
#include <cstring>
#include <random>
#include <stdexcept>

namespace chrono::security {
    namespace {
        using Word = std::uint32_t;
        constexpr Word k[] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

        constexpr Word rotr(Word x, unsigned n){
            return (x >> n) | (x << (32 - n));
        }

        class Sha256 {
                std::array<Word, 8> h_{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                       0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
                std::array<std::uint8_t, 64> buffer_{};
                std::uint64_t bytes_ = 0;
                std::size_t used_ = 0;

                void block(const std::uint8_t *p){
                    Word w[64];
                    for (unsigned i = 0; i < 16; ++i)
                        w[i] = (Word(p[4 * i]) << 24) | (Word(p[4 * i + 1]) << 16) | (Word(p[4 * i + 2]) << 8) |
                               Word(p[4 * i + 3]);
                    for (unsigned i = 16; i < 64; ++i){
                        const Word a = w[i - 15], b = w[i - 2];
                        w[i] = w[i - 16] + (rotr(a, 7) ^ rotr(a, 18) ^ (a >> 3)) + w[i - 7] +
                               (rotr(b, 17) ^ rotr(b, 19) ^ (b >> 10));
                    }
                    Word a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
                    for (unsigned i = 0; i < 64; ++i){
                        const Word t1 =
                            h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
                        const Word t2 =
                            (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
                        h = g;
                        g = f;
                        f = e;
                        e = d + t1;
                        d = c;
                        c = b;
                        b = a;
                        a = t1 + t2;
                    }
                    h_[0] += a;
                    h_[1] += b;
                    h_[2] += c;
                    h_[3] += d;
                    h_[4] += e;
                    h_[5] += f;
                    h_[6] += g;
                    h_[7] += h;
                }

            public:
                void update(const std::uint8_t *p, std::size_t n){
                    bytes_ += n;
                    while (n){
                        const auto take = std::min(n, buffer_.size() - used_);
                        std::memcpy(buffer_.data() + used_, p, take);
                        used_ += take;
                        p += take;
                        n -= take;
                        if (used_ == 64){
                            block(buffer_.data());
                            used_ = 0;
                        }
                    }
                }

                Digest finish(){
                    const auto bits = bytes_ * 8;
                    buffer_[used_++] = 0x80;
                    if (used_ > 56){
                        std::fill(buffer_.begin() + used_, buffer_.end(), 0);
                        block(buffer_.data());
                        used_ = 0;
                    }
                    std::fill(buffer_.begin() + used_, buffer_.begin() + 56, 0);
                    for (unsigned i = 0; i < 8; ++i)
                        buffer_[63 - i] = std::uint8_t(bits >> (8 * i));
                    block(buffer_.data());
                    Digest out{};
                    for (unsigned i = 0; i < 32; ++i)
                        out[i] = std::uint8_t(h_[i / 4] >> (24 - 8 * (i % 4)));
                    return out;
                }
        };

        class Hmac {
                Sha256 inner_, outer_;

            public:
                explicit Hmac(std::string_view key){
                    std::array<std::uint8_t, 64> pad{};
                    if (key.size() > 64){
                        Sha256 s;
                        s.update(reinterpret_cast<const std::uint8_t *>(key.data()), key.size());
                        auto h = s.finish();
                        std::copy(h.begin(), h.end(), pad.begin());
                    } else if (!key.empty())
                        std::memcpy(pad.data(), key.data(), key.size());
                    for (auto &b : pad)
                        b ^= 0x36;
                    inner_.update(pad.data(), pad.size());
                    for (auto &b : pad)
                        b ^= 0x36 ^ 0x5c;
                    outer_.update(pad.data(), pad.size());
                }

                Digest run(const std::uint8_t *bytes, std::size_t n, bool first = false) const{
                    auto i = inner_;
                    i.update(bytes, n);
                    if (first){
                        constexpr std::uint8_t block[] = {0, 0, 0, 1};
                        i.update(block, 4);
                    }
                    const auto h = i.finish();
                    auto o = outer_;
                    o.update(h.data(), h.size());
                    return o.finish();
                }
        };
    }

    Digest pbkdf2Sha256(std::string_view password, std::string_view salt, unsigned iterations){
        if (iterations == 0)
            throw std::invalid_argument("PBKDF2 iterations must be positive");
        const Hmac h(password);
        auto u = h.run(reinterpret_cast<const std::uint8_t *>(salt.data()), salt.size(), true);
        auto out = u;
        for (unsigned i = 1; i < iterations; ++i){
            u = h.run(u.data(), u.size());
            for (std::size_t j = 0; j < out.size(); ++j)
                out[j] ^= u[j];
        }
        return out;
    }

    bool randomSalt(Salt &salt) noexcept{
        try{
            std::random_device device;
            std::uniform_int_distribution<unsigned> dist(0, 255);
            for (auto &b : salt)
                b = static_cast<std::uint8_t>(dist(device));
            return true;
        } catch (...){
            return false;
        }
    }
}
