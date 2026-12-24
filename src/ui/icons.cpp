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

// Bitmap of w x h pixels from srcW x srcH pixels.
ibitmap* scaled(const unsigned char* src, int srcW, int srcH, int w, int h) {
    auto* b = static_cast<ibitmap*>(std::malloc(sizeof(ibitmap) + static_cast<size_t>(w) * h));
    if (!b) return nullptr;
    b->width = static_cast<unsigned short>(w);
    b->height = static_cast<unsigned short>(h);
    b->depth = 8;
    b->scanline = static_cast<unsigned short>(w);
    for (int y = 0; y < h; ++y) {
        int y0 = y * srcH / h, y1 = std::max(y0 + 1, (y + 1) * srcH / h);
        for (int x = 0; x < w; ++x) {
            int x0 = x * srcW / w, x1 = std::max(x0 + 1, (x + 1) * srcW / w);
            int sum = 0, n = 0;
            for (int sy = y0; sy < y1; ++sy)
                for (int sx = x0; sx < x1; ++sx) {
                    sum += src[sy * srcW + sx];
                    ++n;
                }
            b->data[y * w + x] = static_cast<unsigned char>(sum / n);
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
    if (!b) b = scaled(DATA[index], SRC, SRC, size, size);
    if (b) DrawBitmap(x, y, b);
}

bool drawAppIcon(const std::string& text, int x, int y, int size) {
    if (text.empty() || size <= 0) return false;
    ibitmap*& b = appCache[std::make_pair(text, size)];
    if (!b) {
        const std::string pixels = decodeIcon(text);
        if (pixels.empty()) return false;
        b = scaled(reinterpret_cast<const unsigned char*>(pixels.data()), ICON_SIZE, ICON_SIZE, size, size);
    }
    if (b) DrawBitmap(x, y, b);
    return true;
}

void drawPicture(const Picture& p, int x, int y, int w, int h) {
    int pw = 0, ph = 0;
    fitPicture(p, w - 4, h - 4, pw, ph);
    ibitmap* b = scaled(reinterpret_cast<const unsigned char*>(p.pixels.data()), p.width, p.height, pw, ph);
    if (!b) return;
    x += (w - pw) / 2;
    y += (h - ph) / 2;
    DrawBitmap(x, y, b);
    std::free(b);
    DrawRect(x - 2, y - 2, pw + 4, ph + 4, BLACK);
}

}  // namespace mk
