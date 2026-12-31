#include "oldfiles.h"

#include <cstdio>

#include "fsutil.h"

namespace mk {

void moveOldFiles(const std::string& own) {
    removeFile(own + "/THIRD-PARTY-LICENSES.txt");
    const struct {
        const char *before, *now;
        bool join;  // lines about applications; the others are worth nothing next to a new file
    } files[] = {{"restart.txt", "restart", false}, {"log.txt", "market.log", false}, {"asked.txt", "asked", true},
                 {"works.txt", "works", true},      {"stars.txt", "stars", true},     {"groups.txt", "groups", true}};
    for (const auto& f : files) {
        const std::string before = own + "/data/" + f.before, now = own + "/data/" + f.now;
        std::string old, text;
        if (!fileExistsOnDisk(before)) continue;
        if (!fileExistsOnDisk(now)) {
            std::rename(before.c_str(), now.c_str());
            continue;
        }
        // both are there when an older version was copied back by hand; the last line of an application counts
        if (f.join) {
            if (!readFile(before, old) || !readFile(now, text)) continue;
            if (!old.empty() && old.back() != '\n') old += '\n';
            if (!writeFileAtomic(now, old + text)) continue;
        }
        removeFile(before);
    }
}

}  // namespace mk
