// The bitmaps of tools/make_ui_icons.py and tools/make_icon.py,
// scaled to the needed size with area averaging and cached.
#include "icons.h"

#include "appicon.h"

#include <inkview.h>

#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <dlfcn.h>
#include <map>
#include <tuple>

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
    // every pixel is the average of the area it covers, with the parts of the pixels at its edges
    auto share = [](int i, double from, double to) { return std::min(to, i + 1.0) - std::max(from, static_cast<double>(i)); };
    for (int y = 0; y < h; ++y) {
        const double y0 = static_cast<double>(y) * srcH / h, y1 = static_cast<double>(y + 1) * srcH / h;
        for (int x = 0; x < w; ++x) {
            const double x0 = static_cast<double>(x) * srcW / w, x1 = static_cast<double>(x + 1) * srcW / w;
            double sum = 0, area = 0;
            for (int sy = static_cast<int>(y0); sy < srcH && sy < y1; ++sy)
                for (int sx = static_cast<int>(x0); sx < srcW && sx < x1; ++sx) {
                    const double part = share(sy, y0, y1) * share(sx, x0, x1);
                    sum += part * src[sy * srcW + sx];
                    area += part;
                }
            b->data[y * w + x] = static_cast<unsigned char>(sum / area + 0.5);
        }
    }
    return b;
}

std::map<std::tuple<int, int, int, int>, ibitmap*> cache;
std::map<std::tuple<std::string, int, bool>, ibitmap*> appCache;
bool dark = false;

}  // namespace

bool followDarkMode() {
    auto allow = reinterpret_cast<void (*)(int)>(dlsym(RTLD_DEFAULT, "IvSetAppCapability"));
    if (!allow || !dlsym(RTLD_DEFAULT, "IvGetScreenModeInversion")) return false;
    allow(1 << 0);  // APP_CAPABILITY_SUPPORT_SCREEN_INVERSION
    return true;
}

bool inverted() {
    static const auto get = reinterpret_cast<bool (*)()>(dlsym(RTLD_DEFAULT, "IvGetScreenModeInversion"));
    return get && get();
}

void setDark(bool on) { dark = on; }
bool isDark() { return dark; }
int shade(int gray) { return dark ? 0xffffff - gray : gray; }

void drawIcon(Icon icon, int x, int y, int size, int color, int background) {
    int index = static_cast<int>(icon) - 1;
    if (index < 0 || index >= COUNT || size <= 0) return;
    ibitmap*& b = cache[std::make_tuple(index, size, color, background)];
    if (!b) {
        b = scaled(DATA[index], SRC, SRC, size, size);
        const int line = color & 0xff, around = background & 0xff;
        for (int i = 0; b && i < size * size; ++i) b->data[i] = static_cast<unsigned char>(line + b->data[i] * (around - line) / 255);
    }
    if (b) DrawBitmap(x, y, b);
}

bool drawAppIcon(const std::string& text, int x, int y, int size) {
    if (text.empty() || size <= 0) return false;
    ibitmap*& b = appCache[std::make_tuple(text, size, dark)];
    if (!b) {
        const std::string pixels = decodeIcon(text);
        if (pixels.empty()) return false;
        b = scaled(reinterpret_cast<const unsigned char*>(pixels.data()), ICON_SIZE, ICON_SIZE, size, size);
        for (int i = 0; b && dark && i < size * size; ++i) b->data[i] = static_cast<unsigned char>(255 - b->data[i]);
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
    for (int i = 0; inverted() && i < pw * ph; ++i) b->data[i] = static_cast<unsigned char>(255 - b->data[i]);
    DrawBitmap(x, y, b);
    std::free(b);
    DrawRect(x - 2, y - 2, pw + 4, ph + 4, ink());
}

}  // namespace mk
