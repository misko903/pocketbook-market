#include "test.h"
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
