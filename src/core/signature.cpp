#include "signature.h"

#include <cstdint>
#include <sstream>

#include "monocypher-ed25519.h"
#include "monocypher.h"

namespace kn {

namespace {

// Standard base64 with padding; "" for anything else.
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

const uint8_t* bytes(const std::string& s, size_t from = 0) {
    return reinterpret_cast<const uint8_t*>(s.data()) + from;
}

std::string line(std::istringstream& in) {
    std::string s;
    std::getline(in, s);
    if (!s.empty() && s.back() == '\r') s.pop_back();
    return s;
}

const size_t HEAD = 10;  // algorithm (2) + key id (8), in front of the key and of the signature

}  // namespace

bool verifyMinisign(const std::string& data, const std::string& minisig, const std::vector<std::string>& keys,
                    const std::string& comment) {
    std::istringstream in(minisig);
    line(in);  // the untrusted comment
    std::string sig = decode64(line(in)), trusted = line(in), global = decode64(line(in));
    const std::string prefix = "trusted comment: ";
    if (sig.size() != HEAD + 64 || sig.compare(0, 2, "ED") != 0 || global.size() != 64 || trusted != prefix + comment)
        return false;
    std::string hash(64, '\0');
    crypto_blake2b(reinterpret_cast<uint8_t*>(&hash[0]), hash.size(), bytes(data), data.size());
    std::string signedComment = sig.substr(HEAD) + comment;
    for (const std::string& text : keys) {
        std::string key = decode64(text);
        if (key.size() != HEAD + 32 || key.compare(0, 2, "Ed") != 0 || key.compare(2, 8, sig, 2, 8) != 0) continue;
        if (crypto_ed25519_check(bytes(sig, HEAD), bytes(key, HEAD), bytes(hash), hash.size()) == 0 &&
            crypto_ed25519_check(bytes(global), bytes(key, HEAD), bytes(signedComment), signedComment.size()) == 0)
            return true;
    }
    return false;
}

}  // namespace kn
