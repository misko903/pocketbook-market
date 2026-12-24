#include "appicon.h"
#include "desktop.h"
#include "fsutil.h"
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
