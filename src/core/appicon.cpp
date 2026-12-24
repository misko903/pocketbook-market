#include "appicon.h"

#include "base64.h"
#include "miniz.h"

namespace mk {

std::string decodeIcon(const std::string& text) {
    const std::string packed = decode64(text);
    std::string pixels(static_cast<size_t>(ICON_SIZE) * ICON_SIZE, '\0');
    mz_ulong size = static_cast<mz_ulong>(pixels.size());
    if (packed.empty() || mz_uncompress(reinterpret_cast<unsigned char*>(&pixels[0]), &size,
                                        reinterpret_cast<const unsigned char*>(packed.data()),
                                        static_cast<mz_ulong>(packed.size())) != MZ_OK || size != pixels.size())
        return std::string();
    return pixels;
}

std::string iconBmp(const std::string& pixels, bool inverted) {
    std::string out = "BM";
    auto number = [&](unsigned value, int bytes) {
        for (int i = 0; i < bytes; ++i) out += static_cast<char>(value >> (8 * i) & 0xff);
    };
    const unsigned row = (ICON_SIZE + 3) / 4 * 4, data = row * ICON_SIZE, start = 14 + 40 + 256 * 4;
    number(start + data, 4);
    number(0, 4);
    number(start, 4);
    number(40, 4);
    number(ICON_SIZE, 4);
    number(ICON_SIZE, 4);  // positive: the rows go from the bottom up
    number(1, 2);
    number(8, 2);
    number(0, 4);
    number(data, 4);
    number(2835, 4);
    number(2835, 4);
    number(256, 4);
    number(0, 4);
    for (unsigned i = 0; i < 256; ++i) number(i * 0x010101, 4);
    for (int y = ICON_SIZE - 1; y >= 0; --y) {
        for (int x = 0; x < ICON_SIZE; ++x) {
            const unsigned char p = static_cast<unsigned char>(pixels[static_cast<size_t>(y) * ICON_SIZE + x]);
            out += static_cast<char>(inverted ? 255 - p : p);
        }
        out.append(row - ICON_SIZE, '\0');
    }
    return out;
}

std::string iconFileOf(const std::string& id, bool focused) {
    return "applications/icons/market_" + id + (focused ? "_f.bmp" : ".bmp");
}

std::vector<MenuItem> menuWithIcons(const App& app) {
    std::vector<MenuItem> out = app.menu;
    if (app.icon.empty()) return out;
    for (MenuItem& m : out)
        if (m.icon.empty()) {
            m.icon = iconFileOf(app.id, false);
            m.iconFocused = iconFileOf(app.id, true);
        }
    return out;
}

}  // namespace mk
