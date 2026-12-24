#include "base64.h"

namespace mk {

std::string decode64(const std::string& s) {
    static const std::string abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (s.empty() || s.size() % 4) return std::string();
    size_t len = s.size();
    while (len > s.size() - 2 && s[len - 1] == '=') --len;
    std::string out;
    unsigned bits = 0;
    int have = 0;
    for (size_t i = 0; i < len; ++i) {
        size_t v = abc.find(s[i]);
        if (v == std::string::npos) return std::string();
        bits = (bits << 6 | static_cast<unsigned>(v)) & 0xffffu;
        have += 6;
        if (have >= 8) {
            have -= 8;
            out += static_cast<char>(bits >> have & 0xffu);
        }
    }
    return out;
}

}  // namespace mk
