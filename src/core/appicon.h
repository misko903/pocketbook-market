// Icons of the applications. The catalogue carries them as base64 of a zlib stream of ICON_SIZE x ICON_SIZE gray
// pixels (0 = black), so the signature covers them; the menu of the firmware needs BMP files.
#pragma once
#include <string>

#include "catalog.h"

namespace mk {

const int ICON_SIZE = 100;

// The pixels; "" when text is not such an icon.
std::string decodeIcon(const std::string& text);
// 8-bit BMP file of the pixels, inverted for the selected item of the menu.
std::string iconBmp(const std::string& pixels, bool inverted);

// Files for an application whose package brings no icon of its own.
std::string iconFileOf(const std::string& id, bool focused);  // relative to the storage
// The menu entries of the application, with these files where the package has no icon.
std::vector<MenuItem> menuWithIcons(const App& app);

}  // namespace mk
