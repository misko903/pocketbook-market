// Texts in Slovak, Czech and English (the default).
#pragma once
#include <string>

namespace kn {

// "sk", "sk_SK", "cs", "cz"... ; anything else -> English.
void setLang(const std::string& code);
// Text for key in the current language; the key itself when unknown.
const char* T(const char* key);
// printf-style formatted text.
std::string Tf(const char* key, ...);
// nullptr-terminated list of all keys.
const char* const* allKeys();

}  // namespace kn
