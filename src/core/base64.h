#pragma once
#include <string>

namespace mk {

// Standard base64 with padding; "" for anything else.
std::string decode64(const std::string& s);

}  // namespace mk
