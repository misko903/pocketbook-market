#include "desktop.h"
#include "test.h"

namespace {

const std::string VIEW =
    R"({"applications":{"UR_notes":{"path":"x"},"PB_Calc":{"path":"/ebrmain/bin/calc.app"}},)"
    R"("view":{"groups":[{"title":"@Games","apps":["PB_Chess"]},{"title":"@General","apps":["PB_Calc"]}]}})";

mk::MenuItem notes() {
    mk::MenuItem m;
    m.id = "U_notes";
    m.path = "applications/notes.app";
    m.title = {{"en", "Notes"}, {"sk", "Poznámky"}};
    m.icon = "applications/icons/n.bmp";
    return m;
}

bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

}  // namespace

TEST(menu_add_and_remove) {
    std::string out, again, removed;
    CHECK(mk::addMenuEntries(VIEW, {notes()}, "sk", out));
    CHECK(has(out, "Poznámky") && has(out, "\"/mnt/ext1/applications/notes.app\"") && has(out, "focused_icon"));
    CHECK(!has(out, "UR_notes"));
    CHECK(has(out, "PB_Calc") && has(out, "PB_Chess"));
    CHECK(out.find("\"U_notes\"", out.find("@General")) != std::string::npos);
    CHECK(!mk::addMenuEntries(out, {notes()}, "sk", again));  // nothing to change
    CHECK(mk::addMenuEntries(out, {notes()}, "en", again));   // another language
    CHECK(mk::removeMenuEntries(out, {"U_notes", "PB_Calc"}, removed));
    CHECK(!has(removed, "U_notes") && has(removed, "PB_Calc"));
    CHECK(!mk::removeMenuEntries(removed, {"U_notes"}, again));
}

TEST(menu_of_an_unexpected_shape_stays) {
    std::string out = "untouched";
    for (const char* bad : {"", "{", "[]", "{}", R"({"applications":{},"view":{"groups":[]}})",
                            R"({"applications":[],"view":{"groups":[{}]}})",
                            R"({"applications":{},"view":{"groups":[{"title":"@General","apps":"x"}]}})"}) {
        CHECK(!mk::addMenuEntries(bad, {notes()}, "en", out));
        CHECK(!mk::removeMenuEntries(bad, {"U_notes"}, out));
    }
    CHECK_EQ(out, "untouched");
}
