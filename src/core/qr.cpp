#include "qr.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace mk {

namespace {

typedef std::vector<uint8_t> Bytes;

const int MAX_VERSION = 10;
// ISO/IEC 18004, level M, versions 1 to 10
const int TOTAL[] = {26, 44, 70, 100, 134, 172, 196, 242, 292, 346};  // all codewords
const int ECC[] = {10, 16, 26, 18, 24, 16, 18, 22, 22, 26};           // correction codewords of one block
const int BLOCKS[] = {1, 1, 1, 2, 2, 4, 4, 4, 5, 5};
const int ALIGN[][3] = {{0, 0, 0},   {6, 18, 0},  {6, 22, 0},  {6, 26, 0},  {6, 30, 0},
                        {6, 34, 0},  {6, 22, 38}, {6, 24, 42}, {6, 26, 46}, {6, 28, 50}};

int dataCodewords(int version) { return TOTAL[version - 1] - ECC[version - 1] * BLOCKS[version - 1]; }
int countBits(int version) { return version < 10 ? 8 : 16; }

uint8_t multiply(uint8_t a, uint8_t b) {  // in GF(256) modulo x^8 + x^4 + x^3 + x^2 + 1
    int r = 0;
    for (int i = 7; i >= 0; --i) {
        r = (r << 1) ^ ((r >> 7) * 0x11D);
        if ((b >> i) & 1) r ^= a;
    }
    return static_cast<uint8_t>(r);
}

Bytes divisor(int degree) {  // Reed-Solomon generator without its leading 1
    Bytes d(static_cast<size_t>(degree), 0);
    d.back() = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; ++i) {
        for (size_t j = 0; j < d.size(); ++j) {
            d[j] = multiply(d[j], root);
            if (j + 1 < d.size()) d[j] = static_cast<uint8_t>(d[j] ^ d[j + 1]);
        }
        root = multiply(root, 2);
    }
    return d;
}

Bytes remainder(const Bytes& data, const Bytes& div) {
    Bytes r(div.size(), 0);
    for (uint8_t b : data) {
        uint8_t factor = static_cast<uint8_t>(b ^ r.front());
        r.erase(r.begin());
        r.push_back(0);
        for (size_t i = 0; i < r.size(); ++i) r[i] = static_cast<uint8_t>(r[i] ^ multiply(div[i], factor));
    }
    return r;
}

Bytes encodeData(const std::string& text, int version) {
    std::vector<bool> bits;
    auto put = [&bits](unsigned value, int n) {
        for (int i = n - 1; i >= 0; --i) bits.push_back((value >> i) & 1);
    };
    const size_t capacity = static_cast<size_t>(dataCodewords(version)) * 8;
    put(4, 4);  // byte mode
    put(static_cast<unsigned>(text.size()), countBits(version));
    for (char c : text) put(static_cast<uint8_t>(c), 8);
    put(0, static_cast<int>(std::min<size_t>(4, capacity - bits.size())));
    while (bits.size() % 8) bits.push_back(false);
    for (unsigned pad = 0xEC; bits.size() < capacity; pad ^= 0xEC ^ 0x11) put(pad, 8);
    Bytes out(bits.size() / 8, 0);
    for (size_t i = 0; i < bits.size(); ++i)
        if (bits[i]) out[i / 8] = static_cast<uint8_t>(out[i / 8] | (0x80 >> (i % 8)));
    return out;
}

// Splits the data into blocks (the longer ones last), adds their correction and interleaves them.
Bytes addCorrection(const Bytes& data, int version) {
    const int blocks = BLOCKS[version - 1];
    const int shortLen = dataCodewords(version) / blocks, longOnes = dataCodewords(version) % blocks;
    const Bytes div = divisor(ECC[version - 1]);
    std::vector<Bytes> parts, ecc;
    auto from = data.begin();
    for (int b = 0; b < blocks; ++b) {
        auto to = from + shortLen + (b >= blocks - longOnes ? 1 : 0);
        parts.push_back(Bytes(from, to));
        ecc.push_back(remainder(parts.back(), div));
        from = to;
    }
    Bytes out;
    for (size_t i = 0; i <= static_cast<size_t>(shortLen); ++i)
        for (const Bytes& p : parts)
            if (i < p.size()) out.push_back(p[i]);
    for (size_t i = 0; i < div.size(); ++i)
        for (const Bytes& e : ecc) out.push_back(e[i]);
    return out;
}

class Drawing {
public:
    explicit Drawing(int version)
        : version_(version), n_(version * 4 + 17), dark_(static_cast<size_t>(n_ * n_)), fixed_(dark_.size()) {
        for (int i = 0; i < n_; ++i) {  // timing
            fix(6, i, i % 2 == 0);
            fix(i, 6, i % 2 == 0);
        }
        finder(3, 3);
        finder(n_ - 4, 3);
        finder(3, n_ - 4);
        const int last = version == 1 ? -1 : version < 7 ? 1 : 2;
        for (int i = 0; i <= last; ++i)
            for (int j = 0; j <= last; ++j) {
                if ((i == 0 && j == 0) || (i == 0 && j == last) || (i == last && j == 0)) continue;  // finders
                alignment(ALIGN[version - 1][i], ALIGN[version - 1][j]);
            }
        format(0);  // reserves the place
        versionInfo();
    }

    void data(const Bytes& code) {
        size_t i = 0;
        for (int right = n_ - 1; right >= 1; right -= 2) {
            if (right == 6) right = 5;  // the timing column
            const bool up = ((right + 1) & 2) == 0;
            for (int v = 0; v < n_; ++v)
                for (int j = 0; j < 2; ++j) {
                    const int x = right - j, y = up ? n_ - 1 - v : v;
                    if (fixed_[at(x, y)] || i >= code.size() * 8) continue;
                    dark_[at(x, y)] = (code[i / 8] >> (7 - i % 8)) & 1;
                    ++i;
                }
        }
    }

    void mask(int m) {  // twice = back
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x)
                if (!fixed_[at(x, y)] && masked(m, x, y)) dark_[at(x, y)] = !dark_[at(x, y)];
    }

    void format(int m) {
        int rem = m;  // level M is 00
        for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
        const int bits = (m << 10 | rem) ^ 0x5412;
        auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
        for (int i = 0; i <= 5; ++i) fix(8, i, bit(i));
        fix(8, 7, bit(6));
        fix(8, 8, bit(7));
        fix(7, 8, bit(8));
        for (int i = 9; i < 15; ++i) fix(14 - i, 8, bit(i));
        for (int i = 0; i < 8; ++i) fix(n_ - 1 - i, 8, bit(i));
        for (int i = 8; i < 15; ++i) fix(8, n_ - 15 + i, bit(i));
        fix(8, n_ - 8, true);
    }

    // The rules of the standard: the lower, the easier to scan.
    int penalty() const {
        int total = 0, darkCount = 0;
        for (int turn = 0; turn < 2; ++turn)
            for (int a = 0; a < n_; ++a) {
                auto cell = [&](int b) { return turn ? dark_[at(a, b)] : dark_[at(b, a)]; };
                int run = 0;
                for (int b = 0; b < n_; ++b) {
                    run = b > 0 && cell(b) == cell(b - 1) ? run + 1 : 1;
                    if (run == 5) total += 3;
                    else if (run > 5) ++total;
                }
                for (int b = 0; b + 11 <= n_; ++b) {  // looks like a finder
                    int w = 0;
                    for (int k = 0; k < 11; ++k) w = w << 1 | (cell(b + k) ? 1 : 0);
                    if (w == 0x5D0 || w == 0x05D) total += 40;
                }
            }
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x) {
                const bool c = dark_[at(x, y)];
                darkCount += c;
                if (x + 1 < n_ && y + 1 < n_ && c == dark_[at(x + 1, y)] && c == dark_[at(x, y + 1)] &&
                    c == dark_[at(x + 1, y + 1)])
                    total += 3;
            }
        const int cells = n_ * n_;
        return total + std::abs(darkCount * 20 - cells * 10) / cells * 10;
    }

    int size() const { return n_; }
    const std::vector<bool>& dark() const { return dark_; }

private:
    size_t at(int x, int y) const { return static_cast<size_t>(y * n_ + x); }

    void fix(int x, int y, bool dark) {
        dark_[at(x, y)] = dark;
        fixed_[at(x, y)] = true;
    }

    void finder(int cx, int cy) {  // with its light border
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = cx + dx, y = cy + dy, d = std::max(std::abs(dx), std::abs(dy));
                if (x >= 0 && x < n_ && y >= 0 && y < n_) fix(x, y, d != 2 && d != 4);
            }
    }

    void alignment(int cx, int cy) {
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx) fix(cx + dx, cy + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
    }

    void versionInfo() {
        if (version_ < 7) return;
        int rem = version_;
        for (int i = 0; i < 12; ++i) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        const int bits = version_ << 12 | rem;
        for (int i = 0; i < 18; ++i) {
            const bool b = ((bits >> i) & 1) != 0;
            fix(n_ - 11 + i % 3, i / 3, b);
            fix(i / 3, n_ - 11 + i % 3, b);
        }
    }

    static bool masked(int m, int x, int y) {
        switch (m) {
            case 0: return (x + y) % 2 == 0;
            case 1: return y % 2 == 0;
            case 2: return x % 3 == 0;
            case 3: return (x + y) % 3 == 0;
            case 4: return (x / 3 + y / 2) % 2 == 0;
            case 5: return x * y % 2 + x * y % 3 == 0;
            case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
            default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
        }
    }

    int version_, n_;
    std::vector<bool> dark_, fixed_;
};

}  // namespace

bool makeQr(const std::string& text, QrCode& out) {
    out = QrCode();
    if (text.empty() || text.size() > QR_MAX_BYTES) return false;
    int version = 1;
    while (4 + countBits(version) + static_cast<int>(text.size()) * 8 > dataCodewords(version) * 8)
        if (++version > MAX_VERSION) return false;
    Drawing d(version);
    d.data(addCorrection(encodeData(text, version), version));
    int best = 0, bestPenalty = -1;
    for (int m = 0; m < 8; ++m) {
        d.mask(m);
        d.format(m);
        const int p = d.penalty();
        if (bestPenalty < 0 || p < bestPenalty) {
            best = m;
            bestPenalty = p;
        }
        d.mask(m);
    }
    d.mask(best);
    d.format(best);
    out.size = d.size();
    out.dark = d.dark();
    return true;
}

}  // namespace mk
