#include "appicon.h"
#include "desktop.h"
#include "fsutil.h"
#include "miniz.h"
#include "picture.h"
#include "test.h"

TEST(icons_of_the_catalogue) {
    std::string json, err;
    mk::Catalog c;
    CHECK(mk::readFile("catalog/catalog.json", json) && mk::parseCatalog(json, c, err));
    for (const mk::App& a : c.apps) {
        const std::string pixels = mk::decodeIcon(a.icon);
        CHECK_EQ(pixels.size(), 10000u);
        const std::string bmp = mk::iconBmp(pixels, false), focused = mk::iconBmp(pixels, true);
        CHECK_EQ(bmp.size(), 11078u);  // as assets/icon.bmp, which the reader shows
        CHECK(bmp.compare(0, 2, "BM") == 0);
        // the first pixel of the file is the lower left one
        CHECK_EQ(static_cast<int>(bmp[1078]), static_cast<int>(pixels[9900]));
        CHECK_EQ(static_cast<unsigned char>(bmp[1078]) + static_cast<unsigned char>(focused[1078]), 255);
        for (const mk::MenuItem& m : mk::menuWithIcons(a)) CHECK(!m.icon.empty() && !m.iconFocused.empty());
    }
    for (const char* bad : {"", "????", "QUJD", "eJwDAAAAAAE="}) CHECK(mk::decodeIcon(bad).empty());
}

TEST(menu_refresh_leaves_out_what_is_not_there) {
    mk::App a;
    a.id = "notes";
    a.icon = "x";
    mk::MenuItem m;
    m.id = "U_notes";
    m.path = "applications/notes.app";
    m.title = {{"en", "Notes"}};
    a.menu = {m};
    std::string view = R"({"applications":{},"view":{"groups":[{"title":"@General","apps":[]}]}})", with, fixed, again;
    CHECK(!mk::refreshMenuEntries(view, mk::menuWithIcons(a), "en", with));  // the user took it out
    CHECK(mk::addMenuEntries(view, a.menu, "en", with));                      // the icon was missing
    CHECK(mk::refreshMenuEntries(with, mk::menuWithIcons(a), "en", fixed));
    CHECK(fixed.find("applications/icons/market_notes.bmp") != std::string::npos);
    CHECK(!mk::refreshMenuEntries(fixed, mk::menuWithIcons(a), "en", again));
}

TEST(pictures) {
    std::string file = std::string("MKP1\x02\x00\x01\x00", 8);
    const unsigned char pixels[2] = {0, 255};
    unsigned char packed[64];
    mz_ulong size = sizeof packed;
    CHECK(mz_compress(packed, &size, pixels, 2) == MZ_OK);
    mk::Picture p;
    CHECK(mk::decodePicture(file + std::string(reinterpret_cast<char*>(packed), size), p));
    CHECK_EQ(p.width, 2);
    CHECK_EQ(p.height, 1);
    CHECK_EQ(p.pixels, std::string("\x00\xff", 2));
    CHECK(!mk::decodePicture(file, p));                                                      // cut off
    file[4] = 3;
    CHECK(!mk::decodePicture(file + std::string(reinterpret_cast<char*>(packed), size), p));  // another size
    file[5] = '\x7f';
    CHECK(!mk::decodePicture(file + std::string(reinterpret_cast<char*>(packed), size), p));  // too large
    p.width = 1000;
    p.height = 500;
    int w = 0, h = 0;
    mk::fitPicture(p, 800, 300, w, h);
    CHECK_EQ(w, 600);
    CHECK_EQ(h, 300);
    mk::fitPicture(p, 2000, 2000, w, h);
    CHECK_EQ(w, 1000);
}
