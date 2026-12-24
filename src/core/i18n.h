// Texts of the market: English (the default), Czech and Slovak in i18n_texts.inc, the others in lang/<code>.inc.
#pragma once
#include <string>
#include <vector>

namespace mk {

// "sk", "sk_SK", "cs", "cz"... ; anything else -> English. Returns the code used, as in the catalogue.
const char* setLang(const std::string& code);
// Codes of all languages.
std::vector<std::string> languages();
// Text for key in the current language; the key itself when unknown.
const char* T(const char* key);
// printf-style formatted text.
std::string Tf(const char* key, ...);
// nullptr-terminated list of all keys.
const char* const* allKeys();

}  // namespace mk
