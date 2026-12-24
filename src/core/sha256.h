// SHA-256 (FIPS 180-4).
#pragma once
#include <string>

namespace kn {

std::string sha256Hex(const std::string& data);  // 64 lower-case hex digits

}  // namespace kn
