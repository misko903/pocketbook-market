// Installs, updates and removes applications on the reader's storage.
//
// Below root (/mnt/ext1), in applications/market/data/ (system/config may be a link to a profile on another storage,
// and files are only renamed from here to applications/):
//   installed.json   what the market has installed: version, files, hash of the main file
//   journal.json     exists only while files are being replaced; recover() finishes or takes back that work
//   stage/, backup/  new files before, and old files after they are moved
// A power cut at any moment leaves the old or the new version, never a mixture.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "catalog.h"

namespace mk {

struct Installed {
    std::string version, main, mainHash;
    std::vector<std::string> files;  // relative to the storage
    std::vector<std::string> data;   // as in App::data
    std::vector<std::string> menu;   // ids of its entries in view.json
};

enum class State {
    None,
    Installed,  // by the market, this version
    Update,     // by the market, an older version
    Changed,    // by the market, but its program is another one now (it updates itself, or was copied by USB)
    Manual,     // copied to the reader without the market
};

class Installer {
public:
    explicit Installer(const std::string& root);
    // Loads installed.json, after recover(). Call once at the start.
    void load();
    const std::map<std::string, Installed>& installed() const { return records_; }
    State state(const App& app) const;
    // package: the downloaded file. Replaces an installed version, and files copied by hand.
    bool install(const App& app, const Build& build, const std::string& package, std::string& err);
    // Deletes the application's files, and its settings when withData is true.
    bool remove(const std::string& id, bool withData, std::string& err);
    // For tests: called before every change of the disk made while the journal exists; false = "power cut".
    std::function<bool()> beforeStep;

private:
    struct Move {
        std::string path;    // the file; its new content is stage/<n>, the old one goes to backup/<n>
        bool isNew = false;  // there was no such file before
        bool drop = false;   // only the old version has it: nothing new comes
    };
    std::string abs(const std::string& rel) const { return root_ + "/" + rel; }
    std::string stage(size_t n) const;
    std::string backup(size_t n) const;
    bool step() const { return !beforeStep || beforeStep(); }
    bool save(std::string& err) const;
    void recover();
    void undo(const std::vector<Move>& moves);
    void finish();
    void removeEmptyDirs(const std::string& file) const;
    void removeTree(const std::string& dir) const;

    std::string root_, dir_;
    std::map<std::string, Installed> records_;
};

}  // namespace mk
