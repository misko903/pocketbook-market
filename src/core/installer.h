// Installs, updates and removes applications on the reader's storage.
//
// Below root (/mnt/ext1), in applications/market/data/ (system/config may be a link to a profile on another storage,
// and files are only renamed from here to applications/):
//   installed.json   what the market has installed: version, files, hash of the main file
//   journal.json     exists only while files are being replaced; recover() finishes or takes back that work
//   previous/<id>/   the version before the last update, with previous.json; restore() brings it back
//   stage/, backup/  new files before, and old files after they are moved
// What is on the storage counts, not only installed.json: applications update themselves and are copied over USB.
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
    std::string skip;                // the version the user went back from: not offered as an update
};

enum class State {
    None,
    Installed,  // this version
    Update,     // an older version
    Changed,    // by the market, but its program is another one now: a newer or an unknown version
    Manual,     // copied to the reader without the market, not known to be older
};

class Installer {
public:
    explicit Installer(const std::string& root);
    // Loads installed.json, after recover(). Call once at the start.
    void load();
    void hidePapers();               // files installed by market 0.7.1 and older get the names of besideBooks()
    const std::map<std::string, Installed>& installed() const { return records_; }
    State state(const App& app) const { return look(app).state; }
    // The version on the reader, "" when there is none or it is not known.
    std::string version(const App& app) const { return look(app).version; }
    // Forgets what it found on the storage; for when somebody else may have changed it.
    void lookAgain() { seen_.clear(); }
    // package: the downloaded file. Replaces an installed version, and files copied by hand.
    bool install(const App& app, const Build& build, const std::string& package, std::string& err);
    // Deletes the application's files, and its settings when withData is true.
    bool remove(const std::string& id, bool withData, std::string& err);
    // The version restore() would bring back, "" when there is none. Kept at an update while there is space for it.
    std::string previous(const std::string& id) const;
    // Goes back to it. Settings stay as they are. The version left behind is not offered as an update any more.
    bool restore(const App& app, std::string& err);
    // Deletes all the previous versions, for more space.
    void forgetPrevious();
    // For tests: called before every change of the disk made while the journal exists; false = "power cut".
    std::function<bool()> beforeStep;

private:
    struct Seen {
        State state;
        std::string version;
    };
    Seen look(const App& app) const;  // reads the programs only once
    Seen lookAtFiles(const App& app) const;
    std::string versionInFiles(const App& app, const Installed* record) const;
    struct Move {
        std::string path;    // the file; its new content is stage/<n>, the old one goes to backup/<n>
        bool isNew = false;  // there was no such file before
        bool drop = false;   // only the old version has it: nothing new comes
    };
    using Put = std::function<bool(const std::string& path, const std::string& content)>;
    // Replaces the files of the application by those that source hands over. keep: the version of the old ones, when they
    // are to be kept for restore().
    bool replace(const std::string& id, Installed record, const std::string& keep, const std::function<bool(const Put&)>& source,
                 std::string& err);
    void keepPrevious(const std::string& id, const Installed& old, const std::vector<Move>& moves) const;
    std::string previousDir(const std::string& id) const { return dir_ + "/previous/" + id; }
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
    mutable std::map<std::string, Seen> seen_;  // by the id and the version in the catalogue
};

}  // namespace mk
