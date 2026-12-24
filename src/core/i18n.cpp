#include "i18n.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

#include "util.h"

namespace mk {

namespace {

struct Text {
    const char* key;
    const char* en;
    const char* cs;
    const char* sk;
};
const Text TEXTS[] = {
#include "i18n_texts.inc"
};

struct Translation {
    const char* key;
    const char* text;
};
const Translation DE[] = {
#include "lang/de.inc"
};
const Translation ES[] = {
#include "lang/es.inc"
};
const Translation FR[] = {
#include "lang/fr.inc"
};
const Translation IT[] = {
#include "lang/it.inc"
};
const Translation PL[] = {
#include "lang/pl.inc"
};

struct Language {
    const char* code;
    const Translation* texts;  // null: a column of TEXTS
    size_t count;
};
template <size_t N>
constexpr Language language(const char* code, const Translation (&texts)[N]) { return {code, texts, N}; }
const Language LANGUAGES[] = {
    {"en", nullptr, 0}, {"cs", nullptr, 0}, {"sk", nullptr, 0},
    language("de", DE), language("es", ES), language("fr", FR), language("it", IT), language("pl", PL),
};

const Language* current = &LANGUAGES[0];

}  // namespace

const char* setLang(const std::string& code) {
    std::string c = toLower(code.substr(0, 2));
    if (c == "cz") c = "cs";
    current = &LANGUAGES[0];
    for (const Language& l : LANGUAGES)
        if (c == l.code) current = &l;
    return current->code;
}

std::vector<std::string> languages() {
    std::vector<std::string> out;
    for (const Language& l : LANGUAGES) out.push_back(l.code);
    return out;
}

const char* T(const char* key) {
    for (size_t i = 0; i < current->count; ++i)
        if (std::strcmp(current->texts[i].key, key) == 0) return current->texts[i].text;
    for (const Text& t : TEXTS)
        if (std::strcmp(t.key, key) == 0)
            return std::strcmp(current->code, "sk") == 0 ? t.sk : std::strcmp(current->code, "cs") == 0 ? t.cs : t.en;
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

}  // namespace mk
