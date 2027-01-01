#include "test.h"
#include "i18n.h"
#include "util.h"
#include "view.h"

TEST(pager_shows_the_page_of_an_item) {
    mk::Pager p(0, 100, 10, 25);
    p.show(9);
    CHECK_EQ(p.page(), 0);
    p.show(10);
    CHECK_EQ(p.page(), 1);
    p.show(99);
    CHECK_EQ(p.page(), 2);
    p.show(-1);
    CHECK_EQ(p.page(), 0);
}

TEST(neighbours_in_a_list) {
    const std::vector<std::string> ids = {"a", "b", "c"};
    CHECK_EQ(mk::neighbour(ids, "b", 1), "c");
    CHECK_EQ(mk::neighbour(ids, "b", -1), "a");
    CHECK_EQ(mk::neighbour(ids, "c", 1), "");
    CHECK_EQ(mk::neighbour(ids, "a", -1), "");
    CHECK_EQ(mk::neighbour(ids, "x", 1), "");
    CHECK_EQ(mk::neighbour({}, "a", 1), "");
}

TEST(letters_without_accents) {
    CHECK_EQ(mk::foldText("Knižnica ŤUKNI Øß"), "kniznica tukni os");
    CHECK_EQ(mk::foldText("Łódź Žižka ſ"), "lodz zizka s");
    CHECK_EQ(mk::foldText("ЧИТАЛКА Ё"), "читалка ё");
    CHECK_EQ(mk::foldText("€5"), "€5");
}

TEST(search_in_the_catalogue) {
    mk::App a;
    a.id = "knihovnicek";
    a.category = a.section = "library";
    a.author = "Anna";
    a.name = {{"en", "Knihovníček"}};
    a.summary = {{"en", "Library loans"}, {"sk", "Výpožičky z knižnice"}};
    CHECK_EQ(mk::searchRank(a, "KNIHOVNIC", "sk"), 0);
    CHECK_EQ(mk::searchRank(a, "vypozicky", "sk"), 1);
    CHECK_EQ(mk::searchRank(a, "knihov anna", "sk"), 1);
    CHECK_EQ(mk::searchRank(a, "loans", "sk"), 1);  // English always
    CHECK_EQ(mk::searchRank(a, "knihov chess", "sk"), -1);
    CHECK_EQ(mk::searchRank(a, " ", "sk"), -1);
}

TEST(search_in_texts) {
    CHECK(mk::hasWords("Hry na webe Sudoku, míny", "miny HRY"));
    CHECK(!mk::hasWords("Hry na webe Sudoku, míny", "miny chess"));
    CHECK(!mk::hasWords("Sudoku", " "));
}

TEST(count_of_news) {
    mk::App a, b, c;
    a.added = a.updated = 202612241404;
    b.added = 202612241404;
    b.updated = 202612270147;
    CHECK_EQ(mk::newsCount({&a, &b, &c}, 202612241404), 1);
    CHECK_EQ(mk::newsCount({&a, &b, &c}, 202612270147), 0);
    CHECK_EQ(mk::newsCount({&a, &b, &c}, 202612010000), 2);
}

TEST(question_whether_it_works) {
    const long long day = 24 * 60 * 60, t = 1000 * day;
    std::map<std::string, long long> since;
    const std::vector<std::string> all = {"a", "b", "c"}, doubtful = {"b", "c"};
    CHECK_EQ(mk::askAbout(since, all, doubtful, t), "");
    CHECK_EQ(mk::askAbout(since, all, doubtful, t + 2 * day), "");
    CHECK_EQ(mk::askAbout(since, all, doubtful, t + 3 * day), "b");
    CHECK_EQ(mk::askAbout(since, all, doubtful, t + 3 * day + 60), "");  // one at a time
    CHECK_EQ(mk::askAbout(since, all, doubtful, t + 6 * day), "c");
    CHECK_EQ(mk::askAbout(since, all, doubtful, t + 60 * day), "");
    CHECK_EQ(mk::askAbout(since, {"a", "b"}, doubtful, t + 60 * day), "");
    CHECK_EQ(since.count("c"), 0u);
    CHECK_EQ(mk::askAbout(since, all, doubtful, t), "");  // installed again, the clock moved back
    CHECK_EQ(mk::askAbout(since, all, doubtful, t + 3 * day), "c");
}

TEST(what_is_new) {
    mk::setLang("en");
    mk::App a;
    a.summary = {{"en", "Notes"}};
    a.added = a.updated = 202612241404;
    CHECK_EQ(mk::newsText(a, "en"), "Added Dec 24 · Notes");
    a.updated = 202612270147;
    CHECK_EQ(mk::newsText(a, "en"), "Updated Dec 27 · Notes");
}

TEST(number_text) {
    CHECK_EQ(mk::numberText(7), "7");
    CHECK_EQ(mk::numberText(123), "123");
    CHECK_EQ(mk::numberText(1234567), "1\xC2\xA0" "234\xC2\xA0" "567");
}

TEST(app_list) {
    const std::vector<std::string> ids = {"brogue", "koreader"};
    CHECK(mk::readAppList("\xEF\xBB\xBF# remark\r\nbrogue  # Brogue\r\n\r\n  koreader\nbrogue\n#gone") == ids);
    CHECK(mk::readAppList("").empty());
    mk::Catalog c;
    c.apps.resize(1);
    c.apps[0].id = "brogue";
    c.apps[0].name["en"] = "Brogue";
    const std::string text = mk::writeAppList(ids, c, "en");
    CHECK(text.find("\nbrogue  # Brogue\nkoreader\n") != std::string::npos);
    CHECK(mk::readAppList(text) == ids);
    CHECK(mk::readAppList(mk::changeAppList(text, "brogue", false, c, "en")) == std::vector<std::string>{"koreader"});
    CHECK(mk::readAppList(mk::changeAppList(text, "dama", true, c, "en")) == (std::vector<std::string>{"brogue", "koreader", "dama"}));
    CHECK(mk::readAppList(mk::changeAppList(text, "koreader", true, c, "en")) == ids);
}
