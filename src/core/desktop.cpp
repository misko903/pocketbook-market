#include "desktop.h"

#include <memory>

#include "cJSON.h"
#include "util.h"

namespace mk {

const char* const VIEW_JSON = "system/config/desktop/view.json";

namespace {

const char* const STORAGE = "/mnt/ext1/";

struct View {
    std::unique_ptr<cJSON, void (*)(cJSON*)> root;
    cJSON *apps = nullptr, *groups = nullptr;
    explicit View(const std::string& json) : root(cJSON_Parse(json.c_str()), cJSON_Delete) {
        apps = cJSON_GetObjectItemCaseSensitive(root.get(), "applications");
        groups = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root.get(), "view"), "groups");
    }
    bool valid() const { return cJSON_IsObject(apps) && cJSON_IsArray(groups) && cJSON_GetArraySize(groups) > 0; }
    bool print(std::string& out) const {
        char* s = cJSON_Print(root.get());
        if (!s) return false;
        out = s;
        cJSON_free(s);
        return true;
    }
};

cJSON* item(const cJSON* o, const char* key) { return cJSON_GetObjectItemCaseSensitive(o, key); }

int indexOf(const cJSON* array, const std::string& value) {
    int i = 0;
    cJSON* a = nullptr;
    cJSON_ArrayForEach(a, array) {
        if (cJSON_IsString(a) && value == a->valuestring) return i;
        ++i;
    }
    return -1;
}

cJSON* groupNamed(const cJSON* groups, const std::string& name) {
    cJSON* g = nullptr;
    cJSON_ArrayForEach(g, groups) {
        cJSON* title = item(g, "title");
        if (!name.empty() && cJSON_IsString(title) && name == title->valuestring) return g;
    }
    return nullptr;
}

// The applications of a group, created when missing; null when it has another shape.
cJSON* listOf(cJSON* group) {
    if (!cJSON_IsObject(group)) return nullptr;
    if (!item(group, "apps")) cJSON_AddArrayToObject(group, "apps");
    cJSON* list = item(group, "apps");
    return cJSON_IsArray(list) ? list : nullptr;
}

// The icons need a relative path, the program an absolute one (see Knihovníček's desktop.h).
cJSON* newEntry(const MenuItem& m, const std::string& lang) {
    cJSON* e = cJSON_CreateObject();
    cJSON_AddStringToObject(e, "path", (STORAGE + m.path).c_str());
    cJSON_AddStringToObject(e, "title", pick(m.title, lang).c_str());
    if (!m.icon.empty()) {
        cJSON_AddStringToObject(cJSON_AddObjectToObject(e, "icon"), "path", m.icon.c_str());
        const std::string& focused = m.iconFocused.empty() ? m.icon : m.iconFocused;
        cJSON_AddStringToObject(cJSON_AddObjectToObject(e, "focused_icon"), "path", focused.c_str());
    }
    return e;
}

std::string userEntryId(const std::string& path) {
    std::string name = path.substr(path.find_last_of('/') + 1);
    return "UR_" + name.substr(0, name.rfind(".app"));
}

}  // namespace

bool addMenuEntries(const std::string& viewJson, const std::vector<MenuItem>& items, const std::string& lang,
                    std::string& out) {
    View v(viewJson);
    if (!v.valid()) return false;
    cJSON* general = groupNamed(v.groups, "@General");
    if (!general) general = cJSON_GetArrayItem(v.groups, 0);
    if (!listOf(general)) return false;

    bool changed = false;
    for (const MenuItem& m : items) {
        const std::string user = userEntryId(m.path);
        if (item(v.apps, user.c_str())) {
            cJSON_DeleteItemFromObjectCaseSensitive(v.apps, user.c_str());
            changed = true;
        }
        cJSON* wanted = newEntry(m, lang);
        cJSON* old = item(v.apps, m.id.c_str());
        if (old && cJSON_Compare(old, wanted, 1)) {
            cJSON_Delete(wanted);
        } else {
            cJSON_DeleteItemFromObjectCaseSensitive(v.apps, m.id.c_str());
            cJSON_AddItemToObject(v.apps, m.id.c_str(), wanted);
            changed = true;
        }
        cJSON* own = listOf(groupNamed(v.groups, m.group));
        cJSON* from = own && m.moveFrom != m.group ? item(groupNamed(v.groups, m.moveFrom), "apps") : nullptr;
        for (int i; (i = indexOf(from, m.id)) >= 0; changed = true) cJSON_DeleteItemFromArray(from, i);
        bool listed = false;  // the user may have moved it to another group
        cJSON* g = nullptr;
        cJSON_ArrayForEach(g, v.groups) listed = listed || indexOf(item(g, "apps"), m.id) >= 0;
        if (!listed) {
            cJSON_AddItemToArray(own ? own : listOf(general), cJSON_CreateString(m.id.c_str()));
            changed = true;
        }
    }
    return changed && v.print(out);
}

bool refreshMenuEntries(const std::string& viewJson, const std::vector<MenuItem>& items, const std::string& lang,
                        std::string& out) {
    std::vector<MenuItem> present;
    {
        View v(viewJson);
        if (!v.valid()) return false;
        for (const MenuItem& m : items)
            if (item(v.apps, m.id.c_str())) present.push_back(m);
    }
    return !present.empty() && addMenuEntries(viewJson, present, lang, out);
}

std::string groupOf(const std::string& viewJson, const std::string& id) {
    View v(viewJson);
    cJSON* g = nullptr;
    cJSON_ArrayForEach(g, v.groups) {
        cJSON* title = item(g, "title");
        if (cJSON_IsString(title) && indexOf(item(g, "apps"), id) >= 0) return title->valuestring;
    }
    return "";
}

bool removeMenuEntries(const std::string& viewJson, const std::vector<std::string>& ids, std::string& out) {
    View v(viewJson);
    if (!v.valid()) return false;
    bool changed = false;
    for (const std::string& id : ids) {
        if (!startsWith(id, "U_")) continue;  // never an entry of the firmware
        if (item(v.apps, id.c_str())) {
            cJSON_DeleteItemFromObjectCaseSensitive(v.apps, id.c_str());
            changed = true;
        }
        cJSON* g = nullptr;
        cJSON_ArrayForEach(g, v.groups) {
            cJSON* list = item(g, "apps");
            for (int i; (i = indexOf(list, id)) >= 0; changed = true) cJSON_DeleteItemFromArray(list, i);
        }
    }
    return changed && v.print(out);
}

OwnGroups parseOwnGroups(const std::string& json) {
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_Parse(json.c_str()), cJSON_Delete);
    OwnGroups own;
    own.on = cJSON_IsTrue(item(root.get(), "on"));
    cJSON* g = nullptr;
    cJSON_ArrayForEach(g, item(root.get(), "groups")) {
        const cJSON* title = item(g, "title");
        if (!cJSON_IsString(title) || !ownGroupTitleOk(title->valuestring)) continue;
        OwnGroup group;
        group.title = title->valuestring;
        cJSON* a = nullptr;
        cJSON_ArrayForEach(a, item(g, "apps"))
            if (cJSON_IsString(a)) group.apps.push_back(a->valuestring);
        own.groups.push_back(group);
    }
    return own;
}

std::string printOwnGroups(const OwnGroups& own) {
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddBoolToObject(root.get(), "on", own.on);
    cJSON* groups = cJSON_AddArrayToObject(root.get(), "groups");
    for (const OwnGroup& group : own.groups) {
        cJSON* g = cJSON_CreateObject();
        cJSON_AddStringToObject(g, "title", group.title.c_str());
        cJSON* apps = cJSON_AddArrayToObject(g, "apps");
        for (const std::string& a : group.apps) cJSON_AddItemToArray(apps, cJSON_CreateString(a.c_str()));
        cJSON_AddItemToArray(groups, g);
    }
    char* s = cJSON_Print(root.get());
    const std::string out = s ? s : "";
    cJSON_free(s);
    return out;
}

bool ownGroupTitleOk(const std::string& title) {
    const size_t MAX = 60;
    if (title.empty() || title.size() > MAX || title[0] == '@' || title != trim(title)) return false;
    for (const char c : title)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return false;
    return true;
}

bool ownGroupsSupported(const std::string& viewJson) {
    View v(viewJson);
    const cJSON* version = item(v.root.get(), "version");
    if (!v.valid() || !cJSON_IsString(version)) return false;
    const std::string have = version->valuestring;
    return have == "5" || have == "6" || have == "7";
}

std::vector<std::string> entriesOf(const std::string& viewJson, const std::string& title) {
    View v(viewJson);
    std::vector<std::string> out;
    cJSON* a = nullptr;
    cJSON_ArrayForEach(a, item(groupNamed(v.groups, title), "apps"))
        if (cJSON_IsString(a)) out.push_back(a->valuestring);
    return out;
}

bool menuWasReset(const std::string& viewJson, const std::vector<std::string>& ids) {
    View v(viewJson);
    if (!v.valid() || ids.empty()) return false;
    for (const std::string& id : ids)
        if (item(v.apps, id.c_str())) return false;
    return true;
}

bool arrangeOwnGroups(const std::string& viewJson, const std::vector<OwnGroup>& wanted,
                      const std::vector<std::string>& retired, const std::map<std::string, std::string>& home,
                      std::string& out) {
    if (!ownGroupsSupported(viewJson)) return false;
    View v(viewJson);
    cJSON* g = nullptr;
    cJSON_ArrayForEach(g, v.groups) if (!listOf(g)) return false;  // an unknown shape: nothing is moved
    cJSON* general = groupNamed(v.groups, "@General");
    if (!general) general = cJSON_GetArrayItem(v.groups, 0);

    std::map<std::string, std::string> place;  // the wanted group of an entry
    std::vector<std::string> titles = retired;
    for (const OwnGroup& w : wanted) {
        if (!ownGroupTitleOk(w.title)) return false;
        titles.push_back(w.title);
        for (const std::string& id : w.apps)
            if (home.count(id) && item(v.apps, id.c_str())) place.emplace(id, w.title);
    }
    bool changed = false;
    auto takeOut = [&](const std::string& id) {
        cJSON_ArrayForEach(g, v.groups)
            for (int i; (i = indexOf(item(g, "apps"), id)) >= 0;) cJSON_DeleteItemFromArray(item(g, "apps"), i);
        changed = true;
    };
    auto put = [&](cJSON* group, const std::string& id) {
        cJSON_AddItemToArray(item(group, "apps"), cJSON_CreateString(id.c_str()));
    };
    for (const std::string& title : titles) {
        if (!ownGroupTitleOk(title)) continue;
        for (const std::string& id : entriesOf(viewJson, title)) {
            const auto original = home.find(id);
            if (original == home.end() || place.count(id)) continue;
            takeOut(id);
            cJSON* to = groupNamed(v.groups, original->second);
            put(to ? to : general, id);
        }
    }
    for (const OwnGroup& w : wanted)
        for (const std::string& id : w.apps) {
            const auto to = place.find(id);
            if (to == place.end() || to->second != w.title) continue;
            cJSON* group = groupNamed(v.groups, w.title);
            int listed = 0;  // in all groups
            cJSON_ArrayForEach(g, v.groups) listed += indexOf(item(g, "apps"), id) >= 0;
            // one that the user has taken out of the menu stays out
            if (!listed || (listed == 1 && group && indexOf(item(group, "apps"), id) >= 0)) continue;
            takeOut(id);
            if (!group) {
                group = cJSON_CreateObject();
                cJSON_AddStringToObject(group, "title", w.title.c_str());
                cJSON_AddStringToObject(group, "sort", "title");
                cJSON_AddArrayToObject(group, "apps");
                cJSON_AddItemToArray(v.groups, group);
            }
            put(group, id);
        }
    for (const std::string& title : titles) {
        cJSON* group = ownGroupTitleOk(title) ? groupNamed(v.groups, title) : nullptr;
        if (!group || group == general || cJSON_GetArraySize(item(group, "apps"))) continue;
        cJSON_Delete(cJSON_DetachItemViaPointer(v.groups, group));
        changed = true;
    }
    return changed && v.print(out);
}

}  // namespace mk
