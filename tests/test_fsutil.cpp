#include "fsutil.h"
#include "helpers.h"
#include "test.h"

TEST(no_text_files_among_the_books) {
    const std::string own = tempReader() + "/applications/market", data = own + "/data";
    mk::renameTextFiles(own);  // nothing there yet
    mk::makeDirs(data);
    for (const char* name : {"restart", "asked", "works", "stars", "groups", "log"}) put(data + "/" + name + ".txt", name);
    put(data + "/stars", "newer");
    put(own + "/THIRD-PARTY-LICENSES.txt", "licences");
    mk::renameTextFiles(own);
    for (const char* name : {"restart", "asked", "works", "groups"}) CHECK_EQ(get(data + "/" + name), name);
    CHECK_EQ(get(data + "/market.log"), "log");
    CHECK_EQ(get(data + "/stars"), "newer");  // what the new version wrote stays
    for (const char* name : {"restart", "asked", "works", "stars", "groups", "log"})
        CHECK_EQ(get(data + "/" + name + ".txt"), "<none>");
    CHECK_EQ(get(own + "/THIRD-PARTY-LICENSES.txt"), "<none>");
}
