#include "picture.h"

#include <algorithm>

#include "miniz.h"

namespace mk {

bool decodePicture(const std::string& file, Picture& out) {
    if (file.size() < 9 || file.compare(0, 4, "MKP1") != 0) return false;
    auto byte = [&](size_t i) { return static_cast<int>(static_cast<unsigned char>(file[i])); };
    out.width = byte(4) | byte(5) << 8;
    out.height = byte(6) | byte(7) << 8;
    if (out.width < 1 || out.height < 1 || out.width > MAX_PICTURE || out.height > MAX_PICTURE) return false;
    out.pixels.assign(static_cast<size_t>(out.width) * out.height, '\0');
    mz_ulong size = static_cast<mz_ulong>(out.pixels.size());
    return mz_uncompress(reinterpret_cast<unsigned char*>(&out.pixels[0]), &size,
                         reinterpret_cast<const unsigned char*>(file.data()) + 8,
                         static_cast<mz_ulong>(file.size() - 8)) == MZ_OK && size == out.pixels.size();
}

void fitPicture(const Picture& p, int w, int h, int& outW, int& outH) {
    outW = std::min(w, p.width);
    outH = outW * p.height / p.width;
    if (outH > h) {
        outH = h;
        outW = outH * p.width / p.height;
    }
    outW = std::max(outW, 1);
    outH = std::max(outH, 1);
}

}  // namespace mk
