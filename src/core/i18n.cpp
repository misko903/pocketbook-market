#include "i18n.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

#include "util.h"

namespace kn {

namespace {

struct Text {
    const char* key;
    const char* en;
    const char* cs;
    const char* sk;
    const char* get(int lang) const { return lang == 2 ? sk : lang == 1 ? cs : en; }
};

const Text TEXTS[] = {
#include "i18n_texts.inc"
};

int current = 0;

}  // namespace

void setLang(const std::string& code) {
    std::string c = toLower(code.substr(0, 2));
    current = c == "sk" ? 2 : (c == "cs" || c == "cz") ? 1 : 0;
}

const char* T(const char* key) {
    for (const Text& t : TEXTS)
        if (std::strcmp(t.key, key) == 0) return t.get(current);
    return key;
}

std::string Tf(const char* key, ...) {
    va_list ap;
    va_start(ap, key);
    va_list ap2;
    va_copy(ap2, ap);
    const char* fmt = T(key);
    int n = std::vsnprintf(nullptr, 0, fmt, ap);
    va_end(ap);
    std::string out;
    if (n > 0) {
        std::vector<char> buf(static_cast<size_t>(n) + 1);
        std::vsnprintf(buf.data(), buf.size(), fmt, ap2);
        out.assign(buf.data(), static_cast<size_t>(n));
    }
    va_end(ap2);
    return out;
}

const char* const* allKeys() {
    static std::vector<const char*> keys;
    if (keys.empty()) {
        for (const Text& t : TEXTS) keys.push_back(t.key);
        keys.push_back(nullptr);
    }
    return keys.data();
}

}  // namespace kn
