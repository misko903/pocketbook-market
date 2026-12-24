// Material Design Icons (Pictogrammers, Apache 2.0) pre-rendered by tools/gen_icons.py,
// scaled to the needed size with area averaging and cached.
#include "icons.h"

#include "appicon.h"

#include <inkview.h>

#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

namespace mk {

namespace {

const int SRC = 128;
const unsigned char DATA[][SRC * SRC] = {
#include "icon_data.inc"
#include "app_icon_data.inc"
};
const int COUNT = sizeof DATA / sizeof DATA[0];

// Square of s pixels from a square of from pixels.
ibitmap* scaled(const unsigned char* src, int from, int s) {
    auto* b = static_cast<ibitmap*>(std::malloc(sizeof(ibitmap) + static_cast<size_t>(s) * s));
    b->width = static_cast<unsigned short>(s);
    b->height = static_cast<unsigned short>(s);
    b->depth = 8;
    b->scanline = static_cast<unsigned short>(s);
    for (int y = 0; y < s; ++y) {
        int y0 = y * from / s, y1 = std::max(y0 + 1, (y + 1) * from / s);
        for (int x = 0; x < s; ++x) {
            int x0 = x * from / s, x1 = std::max(x0 + 1, (x + 1) * from / s);
            int sum = 0, n = 0;
            for (int sy = y0; sy < y1; ++sy)
                for (int sx = x0; sx < x1; ++sx) {
                    sum += src[sy * from + sx];
                    ++n;
                }
            b->data[y * s + x] = static_cast<unsigned char>(sum / n);
        }
    }
    return b;
}

std::map<std::pair<int, int>, ibitmap*> cache;
std::map<std::pair<std::string, int>, ibitmap*> appCache;

}  // namespace

void drawIcon(Icon icon, int x, int y, int size, int /*color*/) {
    int index = static_cast<int>(icon) - 1;
    if (index < 0 || index >= COUNT || size <= 0) return;
    ibitmap*& b = cache[std::make_pair(index, size)];
    if (!b) b = scaled(DATA[index], SRC, size);
    DrawBitmap(x, y, b);
}

bool drawAppIcon(const std::string& text, int x, int y, int size) {
    if (text.empty() || size <= 0) return false;
    ibitmap*& b = appCache[std::make_pair(text, size)];
    if (!b) {
        const std::string pixels = decodeIcon(text);
        if (pixels.empty()) return false;
        b = scaled(reinterpret_cast<const unsigned char*>(pixels.data()), ICON_SIZE, size);
    }
    DrawBitmap(x, y, b);
    return true;
}

}  // namespace mk
