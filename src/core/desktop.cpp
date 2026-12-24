#include "desktop.h"

#include <cstring>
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
    cJSON* target = nullptr;
    cJSON* g = nullptr;
    cJSON_ArrayForEach(g, v.groups) {
        cJSON* title = item(g, "title");
        if (!target && cJSON_IsString(title) && std::strcmp(title->valuestring, "@General") == 0) target = g;
    }
    if (!target) target = cJSON_GetArrayItem(v.groups, 0);
    if (!cJSON_IsObject(target)) return false;
    if (!item(target, "apps")) cJSON_AddArrayToObject(target, "apps");
    cJSON* list = item(target, "apps");
    if (!cJSON_IsArray(list)) return false;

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
        bool listed = false;  // the user may have moved it to another group
        cJSON_ArrayForEach(g, v.groups) listed = listed || indexOf(item(g, "apps"), m.id) >= 0;
        if (!listed) {
            cJSON_AddItemToArray(list, cJSON_CreateString(m.id.c_str()));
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
