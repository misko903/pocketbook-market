// The signed list of applications (catalog.json) and the check whether one of them suits this reader.
#pragma once
#include <array>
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

// The categories shown to people, in this order: the lists of the market and the groups it makes in the menu of the reader.
// They are in the field "section" of the catalogue. The older field "category" stays as it was: the markets before 0.8.0
// know only its values and would leave an application with another one out of their lists.
extern const std::vector<std::string> SECTIONS;
// The section of an application; a missing or unknown one follows from its category. "system" for the market itself.
std::string sectionOf(const std::string& section, const std::string& category);

// Nine groups would be too many in the menu of the reader, most of them with one application. So the market makes only
// these there, each of several sections; "title" is the key of its text. Games stay in the group of the firmware.
struct MenuSections {
    const char* title;
    std::vector<std::string> sections;
};
extern const std::vector<MenuSections> MENU_SECTIONS;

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

struct Comment {  // of a user, approved by the owner of the market
    std::string by, date, model, version, text;
};

struct App {
    std::string id, version, category, section, license, author, source;
    Texts name, summary, description;
    Texts news;                       // what this version brings
    std::string icon;                 // see appicon.h; may be empty
    std::string main;                 // installed file by which the application is recognised
    std::vector<std::string> data;    // its settings, deleted only when the user asks for it
    std::vector<std::string> tested;  // models it was tried on, "634"
    std::vector<std::string> languages;  // of its texts, "sk"; empty = not known
    std::vector<MenuItem> menu;
    std::vector<Build> builds;
    std::vector<Shot> shots;
    std::map<std::string, std::vector<std::string>> confirmedFirmware;  // {"634": {"6.8", "6.10"}}, rising; not all are known
    std::map<std::string, int> confirmed;  // models on which users say it works, and how many of them
    std::vector<Comment> comments;         // the newest first
    std::array<int, 5> stars{};             // how many users gave it 1, 2 … 5 stars
    std::string released;                  // the day of its release on GitHub, "2026-12-26"; "" = not known
    long long downloads = 0;               // of its packages from GitHub, in all the versions; 0 = not known
    std::string notes;                     // of the author, for this version; not translated
    long long added = 0, updated = 0;      // to the catalogue and to this version, YYYYMMDDhhmm; 0 = not known
};

struct Catalog {
    long long serial = 0;
    std::string version;  // for people, "2026.12.7": the seventh of the month; empty in the older ones
    std::vector<App> apps;
    long long ownSerial = 0;  // of the new versions taken over from the robot, 0 = none
    std::string feedback;     // the JSON taken over by addFeedback
    std::string stats;        // and by addStats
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
// The field "others" brings new versions of all the other applications in the same way: a person signs an application only
// once, when it comes into the catalogue. The package must be a release of the repository that the signed catalogue has for
// it; an entry that does not fit is left out alone. The markets up to 0.6.0 do not know this field.
// The field "added" brings whole applications that the owner has approved on GitHub and a person has not signed yet. Their
// packages must be releases of the repository named as their source. One that does not fit, or whose id, program or menu
// entry the catalogue already has, is left out alone. The markets up to 0.6.8 do not know this field.
// The field "dates" tells since when the catalogue has every application and its version; it is only shown.
bool addOwnUpdates(const std::string& json, const std::string& minisig, const std::vector<std::string>& keys,
                   long long minSerial, Catalog& catalog, std::string& err);

// Puts the confirmations and comments of the users to the applications, instead of those they have. Nothing is changed
// when the file cannot be read. It is not signed and says nothing about what may be installed.
bool addFeedback(const std::string& json, Catalog& catalog);
// The same with the numbers of downloads and the release notes of the authors, see tools/stats.py. The notes are left out
// when they belong to another version than the catalogue has.
bool addStats(const std::string& json, Catalog& catalog);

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
    std::string firmware;          // the limit that is not met; for Fit::Tested the one of the users, when only another than here
    bool similar = false;  // Fit::Likely, and it is confirmed on another model with the same processor
};
// The installed file by which the application is recognised, when installed from this build.
std::string mainFile(const App& app, const Build& build);
Compatibility compatibility(const App& app, const Device& device);

}  // namespace mk
