// The signature of the robot on GitHub, see .github/workflows/own-updates.yml. The environment variable ROBOT_KEY holds
// 32 random bytes in base64, only GitHub knows them.
// robot_sign --public     prints the line for src/core/robot_key.inc
// robot_sign own.json     writes own.json.minisig
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

#include "base64.h"
#include "brand.h"
#include "cJSON.h"
#include "fsutil.h"
#include "monocypher-ed25519.h"
#include "monocypher.h"

namespace {

std::string encode64(const std::string& raw) {
    static const char* const ABC = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < raw.size(); i += 3) {
        unsigned v = 0;
        for (size_t k = 0; k < 3; ++k) v = v << 8 | (i + k < raw.size() ? static_cast<unsigned char>(raw[i + k]) : 0u);
        for (size_t k = 0; k < 4; ++k) out += i + k <= raw.size() ? ABC[v >> (18 - 6 * k) & 63] : '=';
    }
    return out;
}

const uint8_t* bytes(const std::string& s) { return reinterpret_cast<const uint8_t*>(s.data()); }

}  // namespace

int main(int argc, char** argv) {
    const char* key = std::getenv("ROBOT_KEY");
    std::string seed = mk::decode64(key ? key : "");
    if (argc != 2 || seed.size() != 32) {
        std::cerr << "robot_sign --public | <own.json>, with 32 bytes in ROBOT_KEY\n";
        return 1;
    }
    uint8_t secret[64], pub[32], id[8];
    crypto_ed25519_key_pair(secret, pub, reinterpret_cast<uint8_t*>(&seed[0]));  // it wipes the seed
    crypto_blake2b(id, sizeof id, pub, sizeof pub);
    const std::string number(reinterpret_cast<char*>(id), sizeof id);
    if (std::string(argv[1]) == "--public") {
        std::cout << encode64("Ed" + number + std::string(reinterpret_cast<char*>(pub), sizeof pub)) << "\n";
        return 0;
    }
    std::string json;
    if (!mk::readFile(argv[1], json)) return 1;
    cJSON* root = cJSON_Parse(json.c_str());
    const cJSON* serial = cJSON_GetObjectItemCaseSensitive(root, "serial");
    if (!cJSON_IsNumber(serial)) return 1;
    const std::string comment = mk::OWN_COMMENT_PREFIX + std::to_string(static_cast<long long>(serial->valuedouble));
    cJSON_Delete(root);
    uint8_t hash[64], sig[64], global[64];
    crypto_blake2b(hash, sizeof hash, bytes(json), json.size());
    crypto_ed25519_sign(sig, secret, hash, sizeof hash);
    const std::string first(reinterpret_cast<char*>(sig), sizeof sig), all = first + comment;
    crypto_ed25519_sign(global, secret, bytes(all), all.size());
    return mk::writeFileAtomic(std::string(argv[1]) + ".minisig",
                               "untrusted comment: signature of the robot\n" + encode64("ED" + number + first) +
                                   "\ntrusted comment: " + comment + "\n" +
                                   encode64(std::string(reinterpret_cast<char*>(global), sizeof global)) + "\n")
               ? 0
               : 1;
}
