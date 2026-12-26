// The signed list of applications (catalog.json) and the check whether one of them suits this reader.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace mk {

using Texts = std::map<std::string, std::string>;  // language ("sk", "cs", "en") -> text
// The text in lang, else in English, else any.
std::string pick(const Texts& t, const std::string& lang);

struct MenuItem {
    std::string id;     // "U_..." key in view.json
    std::string path;   // relative to the storage, "applications/x.app"
    Texts title;
    std::string icon, iconFocused;  // relative to the storage; empty = no icon
    std::string group;     // of the firmware's menu, "@Games"; empty = "@General"
    std::string moveFrom;  // the group the market once put it in; from there it goes to the right one
};

// The group for the entries of an application, by its menu_group ("general", "services", "games") or else its category.
std::string menuGroup(const std::string& chosen, const std::string& category);

struct Build {
    std::string platform;  // "allwinner" (soft-float) or "rk3566" (hard-float)
    std::string minFirmware, maxFirmware;  // "6.8"; empty = any. The maximum includes its own sub-versions
    std::string url, sha256;
    long long size = 0;
    bool zip = true;       // false: the download is the program itself
    // Only this part of the package, a folder with "/" at its end or one file; empty = all of it. The folder itself is
    // left out of the paths, of a file just the name stays.
    std::string from;
    std::string to;        // where the content goes: "applications/..." or "" (root of the storage)
    // Firmware 6.11 does not start a bare program: it goes to applications/<id>/<id>, and
    // applications/<id>.app becomes a script that starts it.
    bool launcher = false;
    std::string program;   // with launcher, the name of the program in the zip
};

struct Shot {  // a screenshot, see picture.h
    std::string url, sha256;
};

struct App {
    std::string id, version, category, license, author, source;
    Texts name, summary, description;
    Texts news;                       // what this version brings
    std::string icon;                 // see appicon.h; may be empty
    std::string main;                 // installed file by which the application is recognised
    std::vector<std::string> data;    // its settings, deleted only when the user asks for it
    std::vector<std::string> tested;  // models it was tried on, "634"
    std::vector<MenuItem> menu;
    std::vector<Build> builds;
    std::vector<Shot> shots;
};

struct Catalog {
    long long serial = 0;
    std::string version;  // for people, "2026.12.7": the seventh of the month; empty in the older ones
    std::vector<App> apps;
    long long ownSerial = 0;  // of the new versions taken over from the robot, 0 = none
    const App* find(const std::string& id) const;
};

// Reads catalog.json without the signature. All or nothing: one bad entry refuses the catalogue.
bool parseCatalog(const std::string& json, Catalog& out, std::string& err);
// Checks the minisign signature by one of keys, that the signed serial is the one in the catalogue and that it
// is not lower than minSerial (an old catalogue passed off as a new one), then parses it.
bool openCatalog(const std::string& json, const std::string& minisig, const std::vector<std::string>& keys,
                 long long minSerial, Catalog& out, std::string& err);

// The market, Brogue and Knihovníček: the robot may update them, and their programs tell their version (installer.cpp).
bool ownApp(const std::string& id);

// The new versions of the owner's applications, signed by the robot on GitHub without a person: it may only raise the
// version of an application of the list in catalog.cpp to another release of the same repository. What the application
// is, which files are its own and what the menu shows stays as it is in the catalogue. All or nothing; an application
// that the catalogue has in the same or a higher version is skipped.
bool addOwnUpdates(const std::string& json, const std::string& minisig, const std::vector<std::string>& keys,
                   long long minSerial, Catalog& catalog, std::string& err);

struct Device {
    std::string platform;  // what the market itself is built for
    std::string model;     // "634", "743k3" (lower case); empty = not known
    std::string firmware;  // "6.10.3425"; empty = not known
};
// "U634.6.10.3425" (GetSoftwareVersion) -> model "634", firmware "6.10.3425".
Device deviceFrom(const std::string& platform, const std::string& softwareVersion);
// -1, 0, 1; a missing part counts as 0, a leading "v" and anything after "-" or "+" is ignored.
int compareVersions(const std::string& a, const std::string& b);

enum class Fit { Tested, Likely, No };
enum class Why { None, Platform, FirmwareOld, FirmwareNew };
struct Compatibility {
    Fit fit = Fit::No;
    Why why = Why::Platform;
    const Build* build = nullptr;  // the one to install; null when fit is No
    std::string firmware;          // the limit that is not met
};
// The installed file by which the application is recognised, when installed from this build.
std::string mainFile(const App& app, const Build& build);
Compatibility compatibility(const App& app, const Device& device);

}  // namespace mk
