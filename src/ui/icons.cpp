// Material Design Icons (Pictogrammers, Apache 2.0) pre-rendered by tools/gen_icons.py,
// scaled to the needed size with area averaging and cached.
#include "icons.h"

#include <inkview.h>

#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

namespace kn {

namespace {

const int SRC = 128;
const unsigned char DATA[][SRC * SRC] = {
#include "icon_data.inc"
#include "app_icon_data.inc"
};
const int COUNT = sizeof DATA / sizeof DATA[0];

std::map<std::pair<int, int>, ibitmap*> cache;

ibitmap* scaled(int index, int s) {
    auto key = std::make_pair(index, s);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    auto* b = static_cast<ibitmap*>(std::malloc(sizeof(ibitmap) + static_cast<size_t>(s) * s));
    b->width = static_cast<unsigned short>(s);
    b->height = static_cast<unsigned short>(s);
    b->depth = 8;
    b->scanline = static_cast<unsigned short>(s);
    const unsigned char* src = DATA[index];
    for (int y = 0; y < s; ++y) {
        int y0 = y * SRC / s, y1 = std::max(y0 + 1, (y + 1) * SRC / s);
        for (int x = 0; x < s; ++x) {
            int x0 = x * SRC / s, x1 = std::max(x0 + 1, (x + 1) * SRC / s);
            int sum = 0, n = 0;
            for (int sy = y0; sy < y1; ++sy)
                for (int sx = x0; sx < x1; ++sx) {
                    sum += src[sy * SRC + sx];
                    ++n;
                }
            b->data[y * s + x] = static_cast<unsigned char>(sum / n);
        }
    }
    cache[key] = b;
    return b;
}

}  // namespace

void drawIcon(Icon icon, int x, int y, int size, int /*color*/) {
    int index = static_cast<int>(icon) - 1;
    if (index < 0 || index >= COUNT || size <= 0) return;
    DrawBitmap(x, y, scaled(index, size));
}

}  // namespace kn
