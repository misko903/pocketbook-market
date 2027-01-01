#include "catalog.h"

#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <memory>
#include <set>

#include "brand.h"
#include "cJSON.h"
#include "safepath.h"
#include "signature.h"
#include "util.h"

namespace mk {

namespace {

const long long MAX_PACKAGE = 64LL * 1024 * 1024;

cJSON* item(const cJSON* o, const char* key) { return cJSON_GetObjectItemCaseSensitive(o, key); }

std::string str(const cJSON* o, const char* key) {
    cJSON* s = item(o, key);
    return cJSON_IsString(s) ? s->valuestring : std::string();
}

Texts texts(const cJSON* o, const char* key) {
    Texts out;
    cJSON* t = nullptr;
    cJSON_ArrayForEach(t, item(o, key)) if (cJSON_IsString(t) && t->valuestring[0]) out[t->string] = t->valuestring;
    return out;
}

// false when the list holds something else than strings
bool strings(const cJSON* o, const char* key, std::vector<std::string>& out) {
    cJSON* s = nullptr;
    cJSON_ArrayForEach(s, item(o, key)) {
        if (!cJSON_IsString(s)) return false;
        out.push_back(s->valuestring);
    }
    return true;
}

bool isHash(const std::string& s) {
    return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string::npos;
}

bool isFirmware(const std::string& s) { return s.empty() || s.find_first_not_of("0123456789.") == std::string::npos; }

// What the robot may update, and where its releases must be.
const struct {
    const char *id, *releases;
} OWN[] = {
    {"market", "https://github.com/misko903/pocketbook-market/releases/download/"},
    {"brogue", "https://github.com/misko903/brogue-pocketbook/releases/download/"},
    {"knihovnicek", "https://github.com/misko903/knihovnicek/releases/download/"},
    {"dama", "https://github.com/misko903/checkers-pocketbook/releases/download/"},
};

bool plainPath(const std::string& s) {  // no way out of the folder
    static const char* const PLAIN = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-/";
    return !s.empty() && s.find_first_not_of(PLAIN) == std::string::npos && s.find("..") == std::string::npos;
}

bool ownRelease(const std::string& id, const std::string& url) {
    for (const auto& o : OWN)
        if (id == o.id && startsWith(url, o.releases)) return plainPath(url.substr(std::strlen(o.releases)));
    return false;
}

// Whether url is a release of the same repository on GitHub as the address in the signed catalogue.
bool sameRepository(const std::string& known, const std::string& url) {
    static const std::string HOST = "https://github.com/", FOLDER = "/releases/download/";
    const size_t at = known.find(FOLDER);
    if (!startsWith(known, HOST) || at == std::string::npos || !plainPath(known.substr(HOST.size()))) return false;
    if (std::count(known.begin() + HOST.size(), known.begin() + at, '/') != 1) return false;  // owner/repository
    const std::string start = known.substr(0, at + FOLDER.size());
    return startsWith(url, start) && plainPath(url.substr(start.size()));
}

// Takes the version, the news and the packages of the entry j over. False, with a unchanged, when a package is not allowed.
bool takeVersion(const cJSON* j, bool own, App& a) {
    App next = a;
    next.version = str(j, "version");
    next.news = texts(j, "news");
    for (Build& b : next.builds) {
        const cJSON *found = nullptr, *n = nullptr;
        const std::string known = b.url;
        cJSON_ArrayForEach(n, item(j, "builds")) if (str(n, "platform") == b.platform && str(n, "min_firmware") == b.minFirmware &&
                                                     str(n, "max_firmware") == b.maxFirmware) found = n;
        if (own && !found) cJSON_ArrayForEach(n, item(j, "builds")) if (str(n, "platform") == b.platform) found = n;
        const cJSON* size = item(found, "size");
        b.url = str(found, "url");
        b.sha256 = str(found, "sha256");
        b.size = cJSON_IsNumber(size) ? static_cast<long long>(size->valuedouble) : 0;
        if (!(own ? ownRelease(a.id, b.url) : sameRepository(known, b.url)) || !isHash(b.sha256) || b.size <= 0 ||
            b.size > MAX_PACKAGE) return false;
    }
    a = next;
    return true;
}

bool readBuild(const cJSON* j, const std::string& id, Build& b, std::string& err) {
    b.platform = str(j, "platform");
    b.minFirmware = str(j, "min_firmware");
    b.maxFirmware = str(j, "max_firmware");
    b.url = str(j, "url");
    b.sha256 = str(j, "sha256");
    cJSON* size = item(j, "size");
    b.size = cJSON_IsNumber(size) ? static_cast<long long>(size->valuedouble) : 0;
    std::string kind = str(j, "kind");
    b.zip = kind == "zip";
    b.to = str(j, "to");
    b.launcher = cJSON_IsTrue(item(j, "launcher"));
    b.program = str(j, "program");
    b.from = str(j, "from");
    if (b.platform.empty()) err = "platform";
    else if (!isFirmware(b.minFirmware) || !isFirmware(b.maxFirmware)) err = "firmware";
    else if (!startsWith(b.url, "https://")) err = "url";
    else if (!isHash(b.sha256)) err = "sha256";
    else if (b.size <= 0 || b.size > MAX_PACKAGE) err = "size";
    else if (kind != "zip" && kind != "file") err = "kind";
    // "to" of a zip is a folder with "/" at its end, or the root; of a program its file
    else if (b.zip && !b.to.empty() && b.to != "applications/" &&
             (b.to.back() != '/' || !installablePath(b.to + "x", id))) err = "to";
    else if (!b.zip && !b.launcher && !installablePath(b.to, id)) err = "to";
    else if (b.launcher ? b.program.empty() == b.zip || (!b.zip && !b.to.empty()) : !b.program.empty()) err = "launcher";
    return err.empty();
}

bool readApp(const cJSON* j, App& a, std::string& err) {
    a.id = str(j, "id");
    a.version = str(j, "version");
    a.category = str(j, "category");
    a.section = sectionOf(str(j, "section"), a.category);
    a.license = str(j, "license");
    a.author = str(j, "author");
    a.source = str(j, "source");
    a.main = str(j, "main");
    a.name = texts(j, "name");
    a.summary = texts(j, "summary");
    a.description = texts(j, "description");
    a.news = texts(j, "news");
    a.icon = str(j, "icon");
    if (!validId(a.id)) err = "id";
    else if (a.version.empty()) err = "version";
    else if (a.license.empty()) err = "license";
    else if (a.name.empty() || a.summary.empty()) err = "name";
    else if (!installablePath(a.main, a.id)) err = "main";
    else if (!strings(j, "data", a.data) || !strings(j, "tested", a.tested)) err = "data";
    if (!err.empty()) return false;
    if (!strings(j, "languages", a.languages)) a.languages.clear();  // only shown, never a reason to refuse
    for (const std::string& d : a.data)
        if (!removableData(d)) {
            err = "data";
            return false;
        }
    cJSON* m = nullptr;
    cJSON_ArrayForEach(m, item(j, "menu")) {
        MenuItem e;
        e.id = str(m, "id");
        e.path = str(m, "path");
        e.title = texts(m, "title");
        e.icon = str(m, "icon");
        e.iconFocused = str(m, "icon_focused");
        e.group = menuGroup(str(j, "menu_group"), a.category);
        if (!startsWith(e.id, "U_") || e.id.size() < 3 || e.title.empty() || !installablePath(e.path, a.id) ||
            (!e.icon.empty() && !installablePath(e.icon, a.id)) ||
            (!e.iconFocused.empty() && !installablePath(e.iconFocused, a.id))) {
            err = "menu";
            return false;
        }
        a.menu.push_back(e);
    }
    cJSON* b = nullptr;
    cJSON_ArrayForEach(b, item(j, "builds")) {
        Build build;
        if (!readBuild(b, a.id, build, err)) return false;
        a.builds.push_back(build);
    }
    if (a.builds.empty()) err = "builds";
    cJSON* s = nullptr;
    cJSON_ArrayForEach(s, item(j, "shots")) {
        Shot shot;
        shot.url = str(s, "url");
        shot.sha256 = str(s, "sha256");
        if (!startsWith(shot.url, "https://") || !isHash(shot.sha256)) err = "shots";
        a.shots.push_back(shot);
    }
    return err.empty();
}

// Whether the robot may offer a, which nobody has signed: all its packages are releases of its own repository on GitHub,
// and nothing of it stands in the place of another application.
bool mayBeAdded(const App& a, const std::vector<App>& apps) {
    if (ownApp(a.id)) return false;
    for (const Build& b : a.builds)
        if (!sameRepository(a.source + "/releases/download/", b.url)) return false;
    for (const App& other : apps) {
        if (other.id == a.id || toLower(other.main) == toLower(a.main)) return false;
        for (const MenuItem& m : a.menu)
            for (const MenuItem& o : other.menu)
                if (m.id == o.id || toLower(m.path) == toLower(o.path)) return false;
    }
    return true;
}

// true when firmware is above max, whose sub-versions still belong to it ("6.10" covers 6.10.3425)
bool above(const std::string& firmware, const std::string& max) {
    return compareVersions(firmware, max) > 0 && !startsWith(firmware, max + ".");
}

}  // namespace

bool ownApp(const std::string& id) {
    for (const auto& o : OWN)
        if (id == o.id) return true;
    return false;
}

std::string pick(const Texts& t, const std::string& lang) {
    auto it = t.find(lang);
    if (it == t.end()) it = t.find("en");
    if (it == t.end()) it = t.begin();
    return it == t.end() ? std::string() : it->second;
}

const App* Catalog::find(const std::string& id) const {
    for (const App& a : apps)
        if (a.id == id) return &a;
    return nullptr;
}

bool parseCatalog(const std::string& json, Catalog& out, std::string& err) {
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_Parse(json.c_str()), cJSON_Delete);
    cJSON* format = item(root.get(), "format");
    cJSON* serial = item(root.get(), "serial");
    cJSON* apps = item(root.get(), "apps");
    err.clear();
    if (!root || !cJSON_IsNumber(serial) || serial->valuedouble < 1 || !cJSON_IsArray(apps)) {
        err = "catalog: not a catalogue";
        return false;
    }
    if (!cJSON_IsNumber(format) || format->valueint != 1) {
        err = "catalog: newer format";
        return false;
    }
    Catalog c;
    c.serial = static_cast<long long>(serial->valuedouble);
    c.version = str(root.get(), "version");
    std::set<std::string> ids, menuIds;
    cJSON* j = nullptr;
    cJSON_ArrayForEach(j, apps) {
        App a;
        std::string why;
        if (readApp(j, a, why) && !ids.insert(a.id).second) why = "id used twice";
        for (const MenuItem& m : a.menu)
            if (why.empty() && !menuIds.insert(m.id).second) why = "menu id used twice";
        if (!why.empty()) {
            err = "catalog: " + a.id + ": " + why;
            return false;
        }
        c.apps.push_back(a);
    }
    out = c;
    return true;
}

bool openCatalog(const std::string& json, const std::string& minisig, const std::vector<std::string>& keys,
                 long long minSerial, Catalog& out, std::string& err) {
    // the serial comes from the signature first, so nothing unsigned is parsed
    const std::string prefix = std::string("trusted comment: ") + SIGNED_COMMENT_PREFIX;
    size_t at = minisig.find(prefix);
    long long serial = at == std::string::npos ? 0 : std::strtoll(minisig.c_str() + at + prefix.size(), nullptr, 10);
    if (serial < 1 || !verifyMinisign(json, minisig, keys, SIGNED_COMMENT_PREFIX + std::to_string(serial))) {
        err = "catalog: bad signature";
        return false;
    }
    if (serial < minSerial) {
        err = "catalog: older than the last one";
        return false;
    }
    Catalog c;
    if (!parseCatalog(json, c, err)) return false;
    if (c.serial != serial) {
        err = "catalog: bad serial";
        return false;
    }
    out = c;
    return true;
}

Device deviceFrom(const std::string& platform, const std::string& softwareVersion) {
    Device d;
    d.platform = platform;
    std::string s = trim(softwareVersion);
    size_t dot = s.find('.');
    if (dot == std::string::npos) return d;
    std::string head = toLower(s.substr(0, dot));
    size_t digit = head.find_first_of("0123456789");
    bool hasModel = !head.empty() && head[0] >= 'a' && head[0] <= 'z' && digit != std::string::npos;
    if (hasModel) d.model = head.substr(digit);
    d.firmware = hasModel ? s.substr(dot + 1) : s;
    if (d.firmware.empty() || !isFirmware(d.firmware)) d.firmware.clear();
    return d;
}

int compareVersions(const std::string& a, const std::string& b) {
    const char *x = a.c_str(), *y = b.c_str();
    if (*x == 'v' || *x == 'V') ++x;
    if (*y == 'v' || *y == 'V') ++y;
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    while (digit(*x) || digit(*y)) {
        char *ex = const_cast<char*>(x), *ey = const_cast<char*>(y);
        long long m = digit(*x) ? std::strtoll(x, &ex, 10) : 0, n = digit(*y) ? std::strtoll(y, &ey, 10) : 0;
        if (m != n) return m < n ? -1 : 1;
        x = *ex == '.' ? ex + 1 : ex;
        y = *ey == '.' ? ey + 1 : ey;
    }
    return 0;
}

bool addOwnUpdates(const std::string& json, const std::string& minisig, const std::vector<std::string>& keys,
                   long long minSerial, Catalog& catalog, std::string& err) {
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_Parse(json.c_str()), cJSON_Delete);
    const cJSON *format = item(root.get(), "format"), *number = item(root.get(), "serial");
    const cJSON* list = item(root.get(), "apps");
    const long long serial = cJSON_IsNumber(number) ? static_cast<long long>(number->valuedouble) : 0;
    err = "own updates: ";
    if (!cJSON_IsNumber(format) || format->valueint != 1 || serial <= 0 || !cJSON_IsArray(list)) {
        err += "format";
        return false;
    }
    if (!verifyMinisign(json, minisig, keys, OWN_COMMENT_PREFIX + std::to_string(serial))) {
        err += "signature";
        return false;
    }
    if (serial < minSerial) {
        err += "older than the last ones";
        return false;
    }
    std::vector<App> apps = catalog.apps;
    const cJSON* j = nullptr;
    cJSON_ArrayForEach(j, list) {
        const std::string id = str(j, "id"), version = str(j, "version");
        for (App& a : apps) {
            if (a.id != id || compareVersions(version, a.version) <= 0) continue;
            if (!takeVersion(j, true, a)) {
                err += id;
                return false;
            }
        }
    }
    cJSON_ArrayForEach(j, item(root.get(), "added")) {
        App a;
        std::string why;
        if (readApp(j, a, why) && mayBeAdded(a, apps)) apps.push_back(a);
    }
    cJSON_ArrayForEach(j, item(root.get(), "others"))
        for (App& a : apps)
            if (a.id == str(j, "id") && !ownApp(a.id) && compareVersions(str(j, "version"), a.version) > 0) takeVersion(j, false, a);
    for (App& a : apps) {
        const cJSON* dates = item(item(root.get(), "dates"), a.id.c_str());
        const cJSON *added = item(dates, "added"), *updated = item(dates, "updated");
        a.added = cJSON_IsNumber(added) ? static_cast<long long>(added->valuedouble) : 0;
        a.updated = cJSON_IsNumber(updated) ? static_cast<long long>(updated->valuedouble) : 0;
    }
    catalog.apps = apps;
    catalog.ownSerial = serial;
    err.clear();
    return true;
}

bool addFeedback(const std::string& json, Catalog& catalog) {
    const size_t MAX_COMMENTS = 50, MAX_TEXT = 2000;  // bytes
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_Parse(json.c_str()), cJSON_Delete);
    const cJSON *format = item(root.get(), "format"), *list = item(root.get(), "apps");
    if (!cJSON_IsNumber(format) || format->valueint != 1 || !cJSON_IsObject(list)) return false;
    for (App& a : catalog.apps) {
        a.confirmed.clear();
        a.confirmedFirmware.clear();
        a.comments.clear();
        a.stars.fill(0);
        const cJSON *entry = item(list, a.id.c_str()), *j = nullptr;
        cJSON_ArrayForEach(j, item(entry, "works"))
            if (j->string && cJSON_IsNumber(j) && j->valueint > 0) a.confirmed[toLower(j->string)] = j->valueint;
        cJSON_ArrayForEach(j, item(entry, "firmware")) {
            const cJSON* f = nullptr;
            cJSON_ArrayForEach(f, j)
                if (j->string && cJSON_IsString(f) && *f->valuestring && isFirmware(f->valuestring))
                    a.confirmedFirmware[toLower(j->string)].push_back(f->valuestring);
        }
        for (int i = 0; i < 5; ++i) {
            const cJSON* n = cJSON_GetArrayItem(item(entry, "stars"), i);
            if (cJSON_IsNumber(n) && n->valueint > 0 && n->valueint < 1000000) a.stars[i] = n->valueint;
        }
        cJSON_ArrayForEach(j, item(entry, "comments")) {
            const Comment c = {str(j, "by"), str(j, "date"), str(j, "model"), str(j, "version"), str(j, "text")};
            if (!c.text.empty() && c.text.size() <= MAX_TEXT && a.comments.size() < MAX_COMMENTS) a.comments.push_back(c);
        }
    }
    catalog.feedback = json;
    return true;
}

bool addStats(const std::string& json, Catalog& catalog) {
    const size_t MAX_NOTES = 4000;  // bytes
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_Parse(json.c_str()), cJSON_Delete);
    const cJSON *format = item(root.get(), "format"), *list = item(root.get(), "apps");
    if (!cJSON_IsNumber(format) || format->valueint != 1 || !cJSON_IsObject(list)) return false;
    for (App& a : catalog.apps) {
        const cJSON *entry = item(list, a.id.c_str()), *n = item(entry, "downloads");
        a.downloads = cJSON_IsNumber(n) && n->valuedouble > 0 && n->valuedouble < 1e12 ? static_cast<long long>(n->valuedouble) : 0;
        const bool same = str(entry, "version") == a.version;
        a.notes = same ? str(entry, "notes") : "";
        a.released = same ? str(entry, "released") : "";
        if (a.notes.size() > MAX_NOTES) a.notes.clear();
    }
    catalog.stats = json;
    return true;
}

std::string mainFile(const App& app, const Build& build) {
    return build.launcher ? "applications/" + app.id + "/" + app.id : app.main;
}

namespace {
// The processor of a model on which an application was confirmed. Those with RK3566: InkPad One, Verta, Verta Color.
std::string platformOf(const std::string& model) {
    return model == "1030" || model == "635" || model == "635k3" ? "rk3566" : "allwinner";
}
}  // namespace

Compatibility compatibility(const App& app, const Device& device) {
    Compatibility best;
    for (const Build& b : app.builds) {
        if (b.platform != device.platform) continue;
        Compatibility c;
        c.build = &b;
        // an unknown firmware refuses nothing: the application then only counts as untested
        if (!device.firmware.empty() && !b.minFirmware.empty() &&
            compareVersions(device.firmware, b.minFirmware) < 0) {
            c.why = Why::FirmwareOld;
            c.firmware = b.minFirmware;
        } else if (!device.firmware.empty() && !b.maxFirmware.empty() && above(device.firmware, b.maxFirmware)) {
            c.why = Why::FirmwareNew;
            c.firmware = b.maxFirmware;
        } else {
            c.why = Why::None;
            c.fit = Fit::Likely;
            for (const std::string& m : app.tested)
                if (!device.model.empty() && toLower(m) == device.model) c.fit = Fit::Tested;
            if (c.fit != Fit::Tested && app.confirmed.count(device.model)) {
                c.fit = Fit::Tested;
                const auto known = app.confirmedFirmware.find(device.model);
                if (known != app.confirmedFirmware.end() && !device.firmware.empty()) {
                    bool here = false;
                    for (const std::string& f : known->second)
                        here |= device.firmware == f || startsWith(device.firmware, f + ".");
                    if (!here) c.firmware = known->second.back();
                }
            }
            if (c.fit == Fit::Likely) {
                for (const std::string& m : app.tested) c.similar |= platformOf(toLower(m)) == device.platform;
                for (const auto& m : app.confirmed) c.similar |= platformOf(m.first) == device.platform;
            }
            return c;
        }
        c.build = nullptr;
        best = c;
    }
    return best;
}

const std::vector<std::string> SECTIONS = {"games", "library", "readers", "news", "stats", "audio", "files", "notes", "tools"};

const std::vector<MenuSections> MENU_SECTIONS = {{"group_reading", {"library", "readers", "news", "stats"}},
                                                 {"cat_audio", {"audio"}},
                                                 {"cat_tools", {"tools", "files", "notes"}}};

std::string sectionOf(const std::string& section, const std::string& category) {
    auto known = [](const std::string& s) { return std::find(SECTIONS.begin(), SECTIONS.end(), s) != SECTIONS.end(); };
    if (category == "system") return category;
    return known(section) ? section : known(category) ? category : category == "reading" ? "readers" : "tools";
}

std::string menuGroup(const std::string& chosen, const std::string& category) {
    if (chosen == "general") return "@General";
    if (chosen == "services" || (chosen.empty() && (category == "library" || category == "audio"))) return "@Services";
    if (chosen == "games" || (chosen.empty() && category == "games")) return "@Games";
    return "@General";
}

}  // namespace mk
