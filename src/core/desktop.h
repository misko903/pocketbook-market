// The entries of the installed applications in the menu of the firmware (config/desktop/view.json).
#pragma once
#include <map>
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

// A group of the user in that menu. It holds only applications installed by the market.
struct OwnGroup {
    std::string title;
    std::vector<std::string> apps;  // ids in the catalogue; one that is not installed waits here
};
struct OwnGroups {
    bool on = false;
    std::vector<OwnGroup> groups;
};
OwnGroups parseOwnGroups(const std::string& json);  // off and empty when the text is damaged
std::string printOwnGroups(const OwnGroups& own);
// Not empty, without control characters and not too long; names with @ belong to the firmware.
bool ownGroupTitleOk(const std::string& title);
// The firmware has a menu of a kind on which own groups are known to be safe.
bool ownGroupsSupported(const std::string& viewJson);
// The entries in the group with this title, empty when there is none.
std::vector<std::string> entriesOf(const std::string& viewJson, const std::string& title);
// None of these entries is there any more: the firmware has put its original menu back.
bool menuWasReset(const std::string& viewJson, const std::vector<std::string>& ids);
// Makes the wanted groups at the end of the menu and moves the entries there. `wanted` has the ids of the entries in apps,
// `home` the original group of every entry of the market: only these are ever moved. Those that are in no wanted group
// leave the groups of `wanted` and `retired` for their original ones, and a group of these that is then empty goes away.
// The groups of the firmware and its entries stay. Returns as addMenuEntries.
bool arrangeOwnGroups(const std::string& viewJson, const std::vector<OwnGroup>& wanted,
                      const std::vector<std::string>& retired, const std::map<std::string, std::string>& home,
                      std::string& out);

}  // namespace mk
