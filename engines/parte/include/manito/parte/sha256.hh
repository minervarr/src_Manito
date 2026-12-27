// SPDX-License-Identifier: AGPL-3.0-or-later
// SHA-256 (FIPS 180-4): thin wrapper over arc::Sha256 of src_ArchiveEngine (hardware SHA instructions when present).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "arc/sha256.hh"

namespace manito::parte {

class Sha256 {
public:
    Sha256();
    void update(const void* data, std::size_t n);
    void update(std::string_view s) { update(s.data(), s.size()); }
    std::array<std::uint8_t, 32> digest();      // finishes; the object must not be updated afterwards
    std::string hex();                          // digest() as 64 lowercase hexadecimal characters
private:
    arc::Sha256 impl_;
};

std::string sha256_hex(std::string_view data);

}  // namespace manito::parte
