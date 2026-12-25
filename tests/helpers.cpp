#include "helpers.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "fsutil.h"
#include "miniz.h"
#include "miniz_zip.h"
#include "monocypher-ed25519.h"
#include "monocypher.h"
#include "sha256.h"

std::string makeZip(const std::vector<std::pair<std::string, std::string>>& files) {
    mz_zip_archive z;
    mz_zip_zero_struct(&z);
    mz_zip_writer_init_heap(&z, 0, 0);
    for (const auto& f : files)
        mz_zip_writer_add_mem(&z, f.first.c_str(), f.second.data(), f.second.size(), MZ_BEST_SPEED);
    void* data = nullptr;
    size_t size = 0;
    mz_zip_writer_finalize_heap_archive(&z, &data, &size);
    std::string out(static_cast<char*>(data), size);
    mz_free(data);
    mz_zip_writer_end(&z);
    return out;
}

std::string makeTarGz(const std::vector<std::pair<std::string, std::string>>& files, char type) {
    std::string tar;
    for (const auto& f : files) {
        char head[512] = {}, size[12];
        std::snprintf(size, sizeof size, "%011o", static_cast<unsigned>(f.second.size()));
        std::memcpy(head, f.first.data(), f.first.size());
        std::memcpy(head + 124, size, 11);
        head[156] = type;
        std::memcpy(head + 257, "ustar", 6);
        tar.append(head, sizeof head).append(f.second);
        tar.resize((tar.size() + 511) / 512 * 512);
    }
    tar.resize(tar.size() + 1024);
    size_t length = 0;
    void* data = tdefl_compress_mem_to_heap(tar.data(), tar.size(), &length, TDEFL_DEFAULT_MAX_PROBES);
    std::string out("\x1f\x8b\x08\0\0\0\0\0\0\x03", 10);
    out.append(static_cast<char*>(data), length).append(4, '\0');  // the checksum is not read
    mz_free(data);
    for (int i = 0; i < 4; ++i) out += static_cast<char>(tar.size() >> 8 * i & 255);
    return out;
}

mk::App makeApp(const std::string& version, const std::string& package, const std::string& to) {
    mk::App a;
    a.id = "notes";
    a.version = version;
    a.main = "applications/notes.app";
    a.data = {"system/config/notes"};
    mk::Build b;
    b.platform = "allwinner";
    b.to = to;
    b.size = static_cast<long long>(package.size());
    b.sha256 = mk::sha256Hex(package);
    a.builds.push_back(b);
    return a;
}

Signer::Signer() {
    unsigned char seed[32];
    std::memset(seed, 7, sizeof seed);
    crypto_ed25519_key_pair(secret, pub, seed);
    key = "";
    std::string raw = "Ed12345678" + std::string(reinterpret_cast<char*>(pub), 32);
    static const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (size_t i = 0; i < raw.size(); i += 3) {
        unsigned v = 0;
        for (size_t k = 0; k < 3; ++k) v = v << 8 | (i + k < raw.size() ? static_cast<unsigned char>(raw[i + k]) : 0u);
        for (size_t k = 0; k < 4; ++k) key += i + k <= raw.size() ? abc[v >> (18 - 6 * k) & 63] : '=';
    }
}

std::string Signer::sign(const std::string& data, const std::string& comment) const {
    unsigned char hash[64], sig[64], global[64];
    crypto_blake2b(hash, 64, reinterpret_cast<const unsigned char*>(data.data()), data.size());
    crypto_ed25519_sign(sig, secret, hash, 64);
    std::string s(reinterpret_cast<char*>(sig), 64), all = s + comment;
    crypto_ed25519_sign(global, secret, reinterpret_cast<const unsigned char*>(all.data()), all.size());
    static const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    auto enc = [](const std::string& raw) {
        std::string out;
        for (size_t i = 0; i < raw.size(); i += 3) {
            unsigned v = 0;
            for (size_t k = 0; k < 3; ++k) v = v << 8 | (i + k < raw.size() ? static_cast<unsigned char>(raw[i + k]) : 0u);
            for (size_t k = 0; k < 4; ++k) out += i + k <= raw.size() ? abc[v >> (18 - 6 * k) & 63] : '=';
        }
        return out;
    };
    return "untrusted comment: test\n" + enc("ED12345678" + s) + "\ntrusted comment: " + comment + "\n" +
           enc(std::string(reinterpret_cast<char*>(global), 64)) + "\n";
}

std::string tempReader() {
    char name[] = "/tmp/market-test-XXXXXX";
    std::string dir = mkdtemp(name);
    mk::makeDirs(dir + "/applications");
    mk::makeDirs(dir + "/system/config");
    return dir;
}

void put(const std::string& path, const std::string& content) {
    mk::makeDirs(path.substr(0, path.find_last_of('/')));
    mk::writeFileAtomic(path, content);
}

std::string get(const std::string& path) {
    std::string s;
    return mk::readFile(path, s) ? s : "<none>";
}
