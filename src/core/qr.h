// QR code (model 2, byte mode, error correction M) of a web address, for the camera of a phone.
#pragma once
#include <string>
#include <vector>

namespace mk {

struct QrCode {
    int size = 0;             // modules on a side, without the quiet zone; 0 = none
    std::vector<bool> dark;  // size * size, row by row
    bool at(int x, int y) const { return dark[static_cast<size_t>(y * size + x)]; }
};

const int QR_QUIET = 4;  // light modules that must surround the code
const size_t QR_MAX_BYTES = 213;  // what version 10, the largest one used here, holds

// false when the text is empty or too long.
bool makeQr(const std::string& text, QrCode& out);

}  // namespace mk
