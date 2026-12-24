// Verification of minisign signatures (https://jedisct1.github.io/minisign/), used for updates.
#pragma once
#include <string>
#include <vector>

namespace kn {

// True when minisig (the text of a .minisig file) is a signature of data by one of the public keys
// ("RW...", the second line of a .pub file) and its signed ("trusted") comment is exactly comment.
// Accepts Ed25519 keys (minisign -G -E), not the SLH-DSA ones of minisign 2, and only the pre-hashed
// form, the default of minisign 0.10 and newer.
bool verifyMinisign(const std::string& data, const std::string& minisig, const std::vector<std::string>& keys,
                    const std::string& comment);

}  // namespace kn
