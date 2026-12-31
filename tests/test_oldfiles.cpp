#include "fsutil.h"
#include "helpers.h"
#include "oldfiles.h"
#include "test.h"

namespace {
const char* const OLD[] = {"THIRD-PARTY-LICENSES.txt", "data/restart.txt", "data/log.txt",   "data/asked.txt",
                           "data/works.txt",           "data/stars.txt",   "data/groups.txt"};

std::string reader() { return tempReader() + "/applications/market"; }
bool noBooks(const std::string& own) {
    for (const char* name : OLD)
        if (get(own + "/" + name) != "<none>") return false;
    return true;
}
}  // namespace

TEST(old_files_keep_their_content) {
    const std::string own = reader();
    for (const char* name : OLD) put(own + "/" + name, std::string(name) + "\n");
    mk::moveOldFiles(own);
    CHECK(noBooks(own));
    CHECK_EQ(get(own + "/data/restart"), "data/restart.txt\n");
    CHECK_EQ(get(own + "/data/market.log"), "data/log.txt\n");
    CHECK_EQ(get(own + "/data/asked"), "data/asked.txt\n");
    CHECK_EQ(get(own + "/data/works"), "data/works.txt\n");
    CHECK_EQ(get(own + "/data/stars"), "data/stars.txt\n");
    CHECK_EQ(get(own + "/data/groups"), "data/groups.txt\n");
    mk::moveOldFiles(own);  // the next start changes nothing
    CHECK_EQ(get(own + "/data/stars"), "data/stars.txt\n");
}

// An older version copied back by hand writes the old files again. The last line of an application counts, so the new
// file goes last: its rounds of the stars are the higher ones.
TEST(old_files_join_the_new_ones) {
    const std::string own = reader();
    put(own + "/data/stars", "notes 2 5\n");
    put(own + "/data/stars.txt", "clock 0 3\nnotes 0 1");
    put(own + "/data/restart", "boot 2\nnotes\n");
    put(own + "/data/restart.txt", "boot 1\nclock\n");
    put(own + "/data/market.log", "new\n");
    put(own + "/data/log.txt", "old\n");
    mk::moveOldFiles(own);
    CHECK(noBooks(own));
    CHECK_EQ(get(own + "/data/stars"), "clock 0 3\nnotes 0 1\nnotes 2 5\n");
    CHECK_EQ(get(own + "/data/restart"), "boot 2\nnotes\n");
    CHECK_EQ(get(own + "/data/market.log"), "new\n");
}

TEST(old_files_stay_when_they_cannot_be_joined) {
    const std::string own = reader();
    put(own + "/data/works", "notes 634\n");
    put(own + "/data/works.txt", "clock 634\n");
    mk::makeDirs(own + "/data/works.tmp");  // in the way of writing
    mk::moveOldFiles(own);
    CHECK_EQ(get(own + "/data/works"), "notes 634\n");
    CHECK_EQ(get(own + "/data/works.txt"), "clock 634\n");
}

TEST(old_files_of_a_new_reader) {
    const std::string own = reader();
    mk::moveOldFiles(own);
    CHECK(!mk::isDir(own));
}
