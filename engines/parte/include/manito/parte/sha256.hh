// SPDX-License-Identifier: AGPL-3.0-or-later
// SHA-256 (FIPS 180-4). Copied from musicAudioCreator (include/nava/sha256.hh and
// src/sha256.cc, same author), renamed namespace nava -> manito::parte.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace manito::parte {

class Sha256 {
public:
    Sha256();
    void update(const void* data, std::size_t n);
    void update(std::string_view s) { update(s.data(), s.size()); }
    std::array<std::uint8_t, 32> digest();      // finishes; the object must not be updated afterwards
    std::string hex();                          // digest() as 64 lowercase hexadecimal characters
private:
    void block(const std::uint8_t* p);
    std::uint32_t h_[8];
    std::uint8_t buf_[64];
    std::size_t used_ = 0;
    std::uint64_t total_ = 0;
};

std::string sha256_hex(std::string_view data);

}  // namespace manito::parte
