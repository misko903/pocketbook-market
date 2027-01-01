#include "desktop.h"
#include <algorithm>

#include "view.h"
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

TEST(menu_groups) {
    CHECK_EQ(mk::sectionOf("files", "tools"), "files");
    CHECK_EQ(mk::sectionOf("", "reading"), "readers");
    CHECK_EQ(mk::sectionOf("from the future", "audio"), "audio");
    CHECK_EQ(mk::sectionOf("", "from the future"), "tools");
    CHECK_EQ(mk::sectionOf("tools", "system"), "system");
    for (const std::string& s : mk::SECTIONS) {  // each has a name and, but for games, one group in the menu
        CHECK(mk::categoryName(s) != s);
        int groups = 0;
        for (const auto& m : mk::MENU_SECTIONS) groups += static_cast<int>(std::count(m.sections.begin(), m.sections.end(), s));
        CHECK_EQ(groups, s == "games" ? 0 : 1);
    }
    CHECK_EQ(mk::menuGroup("", "games"), "@Games");
    CHECK_EQ(mk::menuGroup("", "library"), "@Services");
    CHECK_EQ(mk::menuGroup("", "tools"), "@General");
    CHECK_EQ(mk::menuGroup("services", "tools"), "@Services");
    CHECK_EQ(mk::menuGroup("general", "games"), "@General");
    CHECK_EQ(mk::menuGroup("something new", "games"), "@General");

    mk::MenuItem m = notes();
    m.group = "@Games";
    std::string out, again;
    CHECK(mk::addMenuEntries(VIEW, {m}, "en", out));  // new: at once in its group
    CHECK(out.find("\"U_notes\"", out.find("@Games")) < out.find("@General"));

    m.group = "@General";
    CHECK(mk::addMenuEntries(VIEW, {m}, "en", out));
    m.group = "@Games";
    CHECK(!mk::refreshMenuEntries(out, {m}, "en", again));  // the user's place
    m.moveFrom = "@General";
    CHECK(mk::refreshMenuEntries(out, {m}, "en", again));
    CHECK(again.find("\"U_notes\"", again.find("@Games")) < again.find("@General"));
    CHECK(again.find("\"U_notes\"", again.find("@General")) == std::string::npos);
    CHECK(has(again, "PB_Calc") && has(again, "PB_Chess"));
    CHECK(!mk::refreshMenuEntries(again, {m}, "en", out));  // already there
    CHECK_EQ(mk::groupOf(again, "U_notes"), "@Games");
    CHECK_EQ(mk::groupOf(again, "U_other"), "");
    CHECK_EQ(mk::groupOf("{", "U_notes"), "");

    m.group = "@Services";  // this menu has no such group: it stays, a new one goes to the general group
    m.moveFrom = "@Games";
    CHECK(!mk::refreshMenuEntries(again, {m}, "en", out));
    CHECK(mk::addMenuEntries(VIEW, {m}, "en", out));
    CHECK(out.find("\"U_notes\"", out.find("@General")) != std::string::npos);
}

namespace {

const std::string STOCK =
    R"({"version":"7","applications":{"_comment":["x"],"U_notes":{"path":"n"},"U_chess":{"path":"c"},"U_foreign":{"path":"f"}},)"
    R"("view":{"_comment":["y"],"groups":[{"title":"@General","sort":"title","apps":["PB_Calc","U_notes","U_foreign","PB_Notes"]},)"
    R"({"title":"@Services","sort":"title","apps":["PB_Cloud"]},{"title":"@Games","sort":"title","apps":["PB_Chess","U_chess"]}]}})";
const std::map<std::string, std::string> HOME = {{"U_notes", "@General"}, {"U_chess", "@Games"}};

std::string joined(const std::string& view, const char* title) {
    std::string out;
    for (const std::string& id : mk::entriesOf(view, title)) out += id + " ";
    return out;
}

}  // namespace

TEST(own_groups_and_back) {
    std::string out, again;
    const std::vector<mk::OwnGroup> wanted = {{"Nástroje", {"U_notes", "U_foreign", "PB_Calc", "U_missing"}}, {"Empty", {}}};
    CHECK(mk::arrangeOwnGroups(STOCK, wanted, {}, HOME, out));
    CHECK_EQ(joined(out, "Nástroje"), "U_notes ");                      // only what the market has installed
    CHECK_EQ(joined(out, "@General"), "PB_Calc U_foreign PB_Notes ");  // the rest in its order
    CHECK_EQ(joined(out, "@Games"), "PB_Chess U_chess ");
    CHECK(has(out, "_comment") && !has(out, "Empty"));
    CHECK(out.find("Nástroje") > out.find("@Games"));
    CHECK(!mk::arrangeOwnGroups(out, wanted, {}, HOME, again));
    mk::MenuItem m = notes();
    m.group = "@General";
    CHECK(mk::addMenuEntries(out, {m}, "en", again));  // an update of the application keeps it there
    CHECK_EQ(mk::groupOf(again, "U_notes"), "Nástroje");

    CHECK(mk::arrangeOwnGroups(out, {{"Hry 2", {"U_notes", "U_chess"}}}, {"Nástroje"}, HOME, again));  // renamed
    CHECK_EQ(joined(again, "Hry 2"), "U_notes U_chess ");
    CHECK(!has(again, "Nástroje"));
    CHECK(mk::arrangeOwnGroups(again, {}, {"Hry 2"}, HOME, out));  // switched off
    CHECK_EQ(joined(out, "@General"), "PB_Calc U_foreign PB_Notes U_notes ");
    CHECK_EQ(joined(out, "@Games"), "PB_Chess U_chess ");
    CHECK(!has(out, "Hry 2"));
}

TEST(own_groups_leave_the_rest_alone) {
    std::string out = "untouched";
    const std::vector<mk::OwnGroup> wanted = {{"Mine", {"U_notes"}}};
    auto with = [](const char* from, const char* to) {
        std::string s = STOCK;
        return s.replace(s.find(from), std::string(from).size(), to);
    };
    CHECK(!mk::arrangeOwnGroups(with("\"7\"", "\"8\""), wanted, {}, HOME, out));  // an unknown menu
    CHECK(!mk::arrangeOwnGroups(with("\"7\"", "7"), wanted, {}, HOME, out));
    CHECK(!mk::arrangeOwnGroups(with("[\"PB_Cloud\"]", "\"x\""), wanted, {}, HOME, out));
    CHECK(!mk::arrangeOwnGroups("{", wanted, {}, HOME, out));
    CHECK(!mk::arrangeOwnGroups(STOCK, {{"@Games", {"U_notes"}}}, {"@Services"}, HOME, out));
    CHECK(!mk::arrangeOwnGroups(STOCK, {}, {"@Services", "@Games"}, HOME, out));
    CHECK(!mk::arrangeOwnGroups(with("\"U_notes\",\"U_foreign\"", "\"U_foreign\""), wanted, {}, HOME, out));  // taken out by the user
    CHECK_EQ(out, "untouched");

    // a group the user made by hand keeps what does not belong to the market
    const std::string hand = with("{\"title\":\"@Services\"", "{\"title\":\"Mine\",\"apps\":[\"U_foreign2\",\"U_chess\"]},{\"title\":\"@Services\"");
    CHECK(mk::arrangeOwnGroups(hand, {}, {"Mine"}, HOME, out));
    CHECK_EQ(joined(out, "Mine"), "U_foreign2 ");
}

TEST(own_groups_are_stored) {
    mk::OwnGroups own;
    own.on = true;
    own.titles = {"Nástroje \"x\"", "B"};
    const mk::OwnGroups back = mk::parseOwnGroups(mk::printOwnGroups(own));
    CHECK(back.on && back.titles == own.titles);
    for (const char* bad : {"", "{", "[]", R"({"on":1,"titles":{"a":1}})", R"({"titles":["@Games"]})"}) {
        CHECK(!mk::parseOwnGroups(bad).on);
        CHECK(mk::parseOwnGroups(bad).titles.empty());
    }
    CHECK(mk::ownGroupTitleOk("Nástroje") && !mk::ownGroupTitleOk("") && !mk::ownGroupTitleOk("@General"));
    CHECK(!mk::ownGroupTitleOk("a\nb") && !mk::ownGroupTitleOk(std::string(61, 'a')));
    CHECK(mk::menuWasReset(STOCK, {"U_market"}) && !mk::menuWasReset(STOCK, {"U_market", "U_notes"}));
    CHECK(!mk::menuWasReset("{", {"U_market"}) && !mk::menuWasReset(STOCK, {}));
}
