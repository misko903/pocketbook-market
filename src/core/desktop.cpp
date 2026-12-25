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

}  // namespace mk
