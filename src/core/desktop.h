// The entries of the installed applications in the menu of the firmware (config/desktop/view.json).
#pragma once
#include <string>
#include <vector>

#include "catalog.h"

namespace mk {

extern const char* const VIEW_JSON;  // relative to the storage

// Adds (or corrects) the entries with titles in lang and lists them in their group, else in "@General", or in the first one.
// An entry that is listed stays where it is, only one still in moveFrom goes to its group when the menu has it.
// The firmware's own entry of the same program ("UR_<file name>") is dropped, or it would be shown twice.
// True and the new text in out when something changed; false when all is in place or the file does not have the
// expected shape - it must then stay as it is.
bool addMenuEntries(const std::string& viewJson, const std::vector<MenuItem>& items, const std::string& lang,
                    std::string& out);
// Corrects the entries that are in the menu (another language, a new icon); one that the user or the firmware took out
// stays out.
bool refreshMenuEntries(const std::string& viewJson, const std::vector<MenuItem>& items, const std::string& lang,
                        std::string& out);
// The title of the group that lists the entry, "" for none.
std::string groupOf(const std::string& viewJson, const std::string& id);
// Takes the entries with these ids out of the applications and of all groups.
bool removeMenuEntries(const std::string& viewJson, const std::vector<std::string>& ids, std::string& out);

}  // namespace mk
