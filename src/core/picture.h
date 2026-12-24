// Screenshots of the applications: "MKP1", width and height (2 bytes each, low byte first), then a zlib stream of the
// gray pixels (0 = black). Made from catalog/shots/*.png by tools/build_catalog.py.
#pragma once
#include <string>

namespace mk {

struct Picture {
    int width = 0, height = 0;
    std::string pixels;
};

const int MAX_PICTURE = 2000;  // pixels of one side

bool decodePicture(const std::string& file, Picture& out);
// The largest size with the same proportions that fits into w x h, never larger than the picture itself.
void fitPicture(const Picture& p, int w, int h, int& outW, int& outH);

}  // namespace mk
