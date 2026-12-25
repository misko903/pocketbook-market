#include "safepath.h"

#include <cstring>
#include <sstream>
#include <vector>

#include "brand.h"
#include "util.h"

namespace mk {

namespace {

std::vector<std::string> parts(const std::string& path) {
    std::vector<std::string> out;
    std::istringstream in(path);
    std::string p;
    while (std::getline(in, p, '/')) out.push_back(toLower(p));
    return out;
}

bool oneOf(const std::string& s, std::initializer_list<const char*> list) {
    for (const char* x : list)
        if (s == x) return true;
    return false;
}

// Folders of system/ that belong to the firmware.
bool firmwareFolder(const std::string& name) {
    return oneOf(name, {"config", "bin", "cache", "state", "fonts", "dictionaries", "keyboard", "language", "lib", "log",
                        "logo", "profiles", "resources", "themes", "tmp", "tts", "explorer-3", "library", "favorite",
                        "webbrowser", "share", "sounds", "games", "covers", "rss", "user"});
}

// Folders of system/config/ that belong to the firmware.
bool firmwareConfig(const std::string& name) {
    return oneOf(name, {"desktop", "books", "fonts", "extensions", "active_contents", "settings", "handlers",
                        "network", "reader", "global.cfg", "extensions.cfg", "books.db"});
}

}  // namespace

bool cleanPath(const std::string& path) {
    if (path.empty() || path.size() > 200 || path[0] == '/' || path.back() == '/') return false;
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = path.find('/', start);
        if (end == std::string::npos) end = path.size();
        if (end == start || path[start] == '.' || path[start] == ' ' || path[end - 1] == '.' || path[end - 1] == ' ')
            return false;
        start = end + 1;
    }
    for (unsigned char c : path)
        if (c < 32 || c == 127 || std::strchr("\\:*?\"<>|", c)) return false;
    return true;
}

bool installablePath(const std::string& path, const std::string& appId) {
    const std::string hidden = "applications/." + appId + "/";  // a hidden folder only with the id of the application
    if (startsWith(path, hidden)) return validId(appId) && appId != MARKET_ID && cleanPath(path.substr(hidden.size()));
    if (!cleanPath(path)) return false;
    std::vector<std::string> p = parts(path);
    if (p.size() < 2) return false;
    if (p[0] == "applications") {
        // the market's own files only from the market's own package
        bool own = p[1] == MARKET_ID || p[1] == std::string(MARKET_ID) + ".app";
        return !own || appId == MARKET_ID;
    }
    if (appId == "koreader" && path == "system/bin/koreader.app") return true;  // starts applications/koreader.app
    if (p[0] == "system" && p[1] == "share" && p.size() >= 4 && p[2] == appId) return true;
    return p[0] == "system" && p.size() >= 3 && !firmwareFolder(p[1]);
}

bool removableData(const std::string& path) {
    if (!cleanPath(path)) return false;
    std::vector<std::string> p = parts(path);
    if (p[0] == "applications")  // "icons" is shared by several applications
        return p.size() == 2 && p[1] != MARKET_ID && p[1] != "icons" && p[1].find('.') == std::string::npos;
    if (p[0] != "system" || p.size() < 2) return false;
    if (p[1] == "config") return p.size() == 3 && p[2] != MARKET_ID && !firmwareConfig(p[2]);
    return p.size() == 2 && !firmwareFolder(p[1]);
}

bool validId(const std::string& id) {
    if (id.size() < 2 || id.size() > 40 || id[0] < 'a' || id[0] > 'z') return false;
    for (char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    return true;
}

}  // namespace mk
