#include "installer.h"

#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>

#include "brand.h"
#include "cJSON.h"
#include "fsutil.h"
#include "package.h"
#include "safepath.h"
#include "sha256.h"
#include "util.h"

namespace mk {

namespace {

using Json = std::unique_ptr<cJSON, void (*)(cJSON*)>;

std::string print(const cJSON* j) {
    char* s = cJSON_Print(j);
    std::string out = s ? s : "";
    cJSON_free(s);
    return out;
}

std::string str(const cJSON* o, const char* key) {
    cJSON* s = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(s) ? s->valuestring : std::string();
}

void addList(cJSON* o, const char* key, const std::vector<std::string>& list) {
    cJSON* a = cJSON_AddArrayToObject(o, key);
    for (const std::string& s : list) cJSON_AddItemToArray(a, cJSON_CreateString(s.c_str()));
}

std::vector<std::string> list(const cJSON* o, const char* key) {
    std::vector<std::string> out;
    cJSON* s = nullptr;
    cJSON_ArrayForEach(s, cJSON_GetObjectItemCaseSensitive(o, key)) if (cJSON_IsString(s)) out.push_back(s->valuestring);
    return out;
}

std::string parent(const std::string& path) { return path.substr(0, path.find_last_of('/')); }

bool isLink(const std::string& path) {
    struct stat st;
    return lstat(path.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
}

bool isExecutable(const std::string& path, const std::string& content) {
    return content.compare(0, 4, "\x7f" "ELF") == 0 || content.compare(0, 2, "#!") == 0 ||
           (path.size() > 4 && path.compare(path.size() - 4, 4, ".app") == 0);
}

const char* const ELF = "\x7f" "ELF";
const char* const DIGITS = "0123456789.";

// The versions in a program ("1.2.3" or "v1.2.3" between zeros), or the only line of a file like VERSION.
std::set<std::string> versionsIn(const std::string& path) {
    std::set<std::string> out;
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 4 || st.st_size > 20 * 1024 * 1024) return out;
    auto add = [&](const std::string& s) {
        const std::string v = s.substr(s[0] == 'v' ? 1 : 0);
        if (v.size() < 5 || v.size() > 16 || v.find_first_not_of(DIGITS) != std::string::npos) return;
        if (std::count(v.begin(), v.end(), '.') != 2 || v[0] == '.' || v.back() == '.' || v.find("..") != std::string::npos) return;
        if (v != "11.0.2") out.insert(v);  // the C++ library of the SDK
    };
    char head[4] = {};
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        const size_t n = std::fread(head, 1, 4, f);
        std::fclose(f);
        if (n != 4) return out;
    }
    const bool program = std::equal(head, head + 4, ELF);
    std::string content;
    if ((!program && st.st_size > 32) || !readFile(path, content)) return out;
    if (!program) {
        add(content.substr(0, content.find_first_of("\r\n")));
        return out;
    }
    for (size_t zero = content.find('\0'); zero != std::string::npos;) {
        const size_t next = content.find('\0', zero + 1);
        if (next == std::string::npos) break;
        if (next - zero > 5 && next - zero < 20) add(content.substr(zero + 1, next - zero - 1));
        zero = next;
    }
    return out;
}

}  // namespace

Installer::Installer(const std::string& root) : root_(root), dir_(root + "/applications/" + MARKET_ID + "/data") {}

std::string Installer::stage(size_t n) const { return dir_ + "/stage/" + std::to_string(n); }
std::string Installer::backup(size_t n) const { return dir_ + "/backup/" + std::to_string(n); }

void Installer::load() {
    recover();
    seen_.clear();
    records_.clear();
    std::string text;
    if (!readFile(dir_ + "/installed.json", text)) return;
    Json root(cJSON_Parse(text.c_str()), cJSON_Delete);
    cJSON* j = nullptr;
    cJSON_ArrayForEach(j, root.get()) {
        if (!validId(j->string ? j->string : "")) continue;
        Installed r;
        r.version = str(j, "version");
        r.main = str(j, "main");
        r.mainHash = str(j, "main_sha256");
        r.skip = str(j, "skip");
        r.menu = list(j, "menu");
        // checked again: this file lies on a storage anybody can write to over USB
        for (const std::string& f : list(j, "files"))
            if (installablePath(f, j->string)) r.files.push_back(f);
        for (const std::string& d : list(j, "data"))
            if (removableData(d)) r.data.push_back(d);
        if (installablePath(r.main, j->string)) records_[j->string] = r;
    }
}

void Installer::hidePapers() {
    bool changed = false;
    for (auto& e : records_)
        for (std::string& f : e.second.files) {
            const std::string to = besideBooks(f);
            if (to == f || f == e.second.main) continue;
            // when the power went off before the list was written, the file has its new name already
            if (fileExistsOnDisk(abs(to)) ? fileExistsOnDisk(abs(f)) : std::rename(abs(f).c_str(), abs(to).c_str()) != 0) continue;
            f = to;
            changed = true;
        }
    std::string err;
    if (changed) save(err);
}

bool Installer::save(std::string& err) const {
    Json root(cJSON_CreateObject(), cJSON_Delete);
    for (const auto& e : records_) {
        cJSON* j = cJSON_AddObjectToObject(root.get(), e.first.c_str());
        cJSON_AddStringToObject(j, "version", e.second.version.c_str());
        cJSON_AddStringToObject(j, "main", e.second.main.c_str());
        cJSON_AddStringToObject(j, "main_sha256", e.second.mainHash.c_str());
        if (!e.second.skip.empty()) cJSON_AddStringToObject(j, "skip", e.second.skip.c_str());
        addList(j, "files", e.second.files);
        addList(j, "data", e.second.data);
        addList(j, "menu", e.second.menu);
    }
    if (makeDirs(dir_) && writeFileAtomic(dir_ + "/installed.json", print(root.get()))) return true;
    err = "write: installed.json";
    return false;
}

Installer::Seen Installer::look(const App& app) const {
    const std::string key = app.id + " " + app.version;
    auto it = seen_.find(key);
    if (it == seen_.end()) it = seen_.insert({key, lookAtFiles(app)}).first;
    return it->second;
}

Installer::Seen Installer::lookAtFiles(const App& app) const {
    const auto it = records_.find(app.id);
    if (it == records_.end() || !fileExistsOnDisk(abs(it->second.main))) {
        if (!fileExistsOnDisk(abs(app.main))) return {State::None, ""};
        const std::string found = versionInFiles(app, nullptr);
        const bool older = ownApp(app.id) && !found.empty() && compareVersions(found, app.version) < 0;
        return {older ? State::Update : State::Manual, found};
    }
    const Installed& record = it->second;
    std::string content;
    const bool same = readFile(abs(record.main), content) && sha256Hex(content) == record.mainHash;
    // A script that starts the program stays the same when the application updates itself.
    const bool script = content.compare(0, 4, ELF) != 0;
    std::string found;
    if (!same || ownApp(app.id) || (script && record.version != app.version)) found = versionInFiles(app, &record);
    if (found.empty() && same) found = record.version;
    if (found.empty()) return {State::Changed, ""};
    const int order = compareVersions(found, app.version);
    if (order < 0) return {record.skip == app.version ? State::Installed : State::Update, found};
    return {order > 0 && found != record.version ? State::Changed : State::Installed, found};
}

// The programs hold their version as a string of its own, next to those of libraries. In the owner's applications it is
// the one that is left; in the others only a known version is recognised. Two programs in one package (Allwinner and
// RK3566) may differ, because an application may update only the one it runs: the higher version counts.
std::string Installer::versionInFiles(const App& app, const Installed* record) const {
    const std::string main = record ? record->main : app.main, dir = parent(main);
    std::set<std::string> files = {main};
    if (record) files.insert(record->files.begin(), record->files.end());
    if (std::count(dir.begin(), dir.end(), '/') > 0)  // its own folder: an update may have added a program
        if (DIR* d = opendir(abs(dir).c_str())) {
            while (const dirent* e = readdir(d)) files.insert(dir + "/" + e->d_name);
            closedir(d);
        }
    const bool own = ownApp(app.id);
    const std::string installed = record ? record->version : "";
    std::string best;
    bool wasInstalled = false;
    for (const std::string& f : files) {
        const std::string name = f.substr(f.find_last_of('/') + 1);
        const size_t dot = name.find_last_of('.');
        if (dot != std::string::npos && name.substr(dot) != ".app" && name.substr(dot) != ".bin") continue;
        const std::set<std::string> versions = versionsIn(abs(f));
        if (versions.count(app.version) && !own) return app.version;
        if (versions.count(installed)) wasInstalled = true;
        if (!own) continue;
        const std::string v = versions.size() == 1         ? *versions.begin()
                              : versions.count(app.version) ? app.version
                              : versions.count(installed)   ? installed
                                                            : "";
        if (!v.empty() && (best.empty() || compareVersions(v, best) > 0)) best = v;
    }
    return own ? best : wasInstalled ? installed : "";
}

bool Installer::install(const App& app, const Build& build, const std::string& package, std::string& err) {
    recover();
    Installed record;
    record.version = app.version;
    record.main = mainFile(app, build);
    record.data = app.data;
    for (const MenuItem& m : app.menu) record.menu.push_back(m.id);
    seen_.clear();
    // the market itself is not kept: a broken one could not bring the old one back
    std::string keep = records_.count(app.id) && app.id != MARKET_ID ? version(app) : "";
    if (keep == app.version) keep.clear();
    return replace(app.id, record, keep, [&](const Put& put) { return unpack(package, app, build, put, err); }, err);
}

std::string Installer::previous(const std::string& id) const {
    std::string text;
    if (!records_.count(id) || !readFile(previousDir(id) + "/previous.json", text)) return "";
    return str(Json(cJSON_Parse(text.c_str()), cJSON_Delete).get(), "version");
}

bool Installer::restore(const App& app, std::string& err) {
    recover();
    seen_.clear();
    const std::string dir = previousDir(app.id);
    std::string text;
    err = "write: previous.json";
    if (!validId(app.id) || !records_.count(app.id) || !readFile(dir + "/previous.json", text)) return false;
    const Json root(cJSON_Parse(text.c_str()), cJSON_Delete);
    Installed record;
    record.version = str(root.get(), "version");
    record.main = str(root.get(), "main");
    record.menu = list(root.get(), "menu");
    record.skip = version(app);
    for (const std::string& d : list(root.get(), "data"))
        if (removableData(d)) record.data.push_back(d);
    const std::vector<std::string> files = list(root.get(), "files");
    const bool ok = replace(app.id, record, "", [&](const Put& put) {
        for (size_t i = 0; i < files.size(); ++i) {
            std::string content;
            if (!installablePath(files[i], app.id) || !readFile(dir + "/" + std::to_string(i), content)) {
                err = "write: " + files[i];
                return false;
            }
            if (!put(files[i], content)) return false;
        }
        return true;
    }, err);
    if (ok) {
        removeTree(dir);
        err.clear();
    }
    return ok;
}

void Installer::forgetPrevious() { removeTree(dir_ + "/previous"); }

// The old files are in backup/ now, by the numbers of the moves. A power cut in here only loses them.
void Installer::keepPrevious(const std::string& id, const Installed& old, const std::vector<Move>& moves) const {
    const long long SPARE = 100LL * 1024 * 1024;
    struct statvfs s;
    const std::string dir = previousDir(id);
    removeTree(dir);
    if (statvfs(root_.c_str(), &s) != 0 || static_cast<long long>(s.f_bavail) * static_cast<long long>(s.f_frsize) < SPARE) return;
    if (!makeDirs(dir)) return;
    std::vector<std::string> files;
    for (size_t n = 0; n < moves.size(); ++n) {
        if (moves[n].isNew) continue;
        if (std::rename(backup(n).c_str(), (dir + "/" + std::to_string(files.size())).c_str()) != 0) return removeTree(dir);
        files.push_back(moves[n].path);
    }
    Json j(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddStringToObject(j.get(), "version", old.version.c_str());
    cJSON_AddStringToObject(j.get(), "main", old.main.c_str());
    addList(j.get(), "files", files);
    addList(j.get(), "data", old.data);
    addList(j.get(), "menu", old.menu);
    if (!writeFileAtomic(dir + "/previous.json", print(j.get()))) removeTree(dir);  // the last: without it there is none
}

bool Installer::replace(const std::string& id, Installed record, const std::string& keep,
                        const std::function<bool(const Put&)>& source, std::string& err) {
    seen_.clear();
    removeTree(dir_ + "/stage");
    removeTree(dir_ + "/backup");
    if (!makeDirs(dir_ + "/stage") || !makeDirs(dir_ + "/backup")) {
        err = "write: " + dir_;
        return false;
    }
    std::map<std::string, std::string> owners;  // lower case: FAT does not tell "A" from "a"
    for (const auto& e : records_)
        if (e.first != id)
            for (const std::string& f : e.second.files) owners[toLower(f)] = e.first;

    std::vector<Move> moves;
    std::set<std::string> fresh;
    bool ok = source([&](const std::string& path, const std::string& content) {
        auto owner = owners.find(toLower(path));
        if (owner != owners.end()) {
            err = "conflict: " + owner->second;
            return false;
        }
        if (isDir(abs(path)) || isLink(abs(path))) {
            err = "write: " + path;
            return false;
        }
        const std::string to = stage(moves.size());
        if (!writeFileAtomic(to, content)) {
            err = "write: " + path;
            return false;
        }
        if (isExecutable(path, content)) chmod(to.c_str(), 0755);
        if (path == record.main) record.mainHash = sha256Hex(content);
        Move m;
        m.path = path;
        m.isNew = !fileExistsOnDisk(abs(path));
        moves.push_back(m);
        record.files.push_back(path);
        fresh.insert(toLower(path));
        return true;
    });
    if (ok && record.mainHash.empty()) {
        err = "package: " + record.main + " is missing";
        ok = false;
    }
    if (!ok) {
        finish();
        return false;
    }
    auto old = records_.find(id);
    if (old != records_.end())
        for (const std::string& f : old->second.files)
            if (!fresh.count(toLower(f)) && fileExistsOnDisk(abs(f))) {
                Move m;
                m.path = f;
                m.drop = true;
                moves.push_back(m);
            }

    Json journal(cJSON_CreateObject(), cJSON_Delete);
    cJSON* a = cJSON_AddArrayToObject(journal.get(), "moves");
    for (const Move& m : moves) {
        cJSON* j = cJSON_CreateObject();
        cJSON_AddStringToObject(j, "path", m.path.c_str());
        cJSON_AddBoolToObject(j, "new", m.isNew);
        cJSON_AddBoolToObject(j, "drop", m.drop);
        cJSON_AddItemToArray(a, j);
    }
    cJSON_AddStringToObject(journal.get(), "id", id.c_str());
    cJSON_AddStringToObject(journal.get(), "version", record.version.c_str());
    if (!writeFileAtomic(dir_ + "/journal.json", print(journal.get()))) {
        err = "write: journal.json";
        finish();
        return false;
    }
    sync();
    for (size_t n = 0; n < moves.size(); ++n) {
        const Move& m = moves[n];
        const std::string file = abs(m.path);
        if (!m.isNew) {
            if (!step()) return false;
            if (std::rename(file.c_str(), backup(n).c_str()) != 0) {
                ok = false;
                err = "write: " + m.path;
                break;
            }
        }
        if (m.drop) continue;
        if (!step()) return false;
        if (!makeDirs(parent(file)) || std::rename(stage(n).c_str(), file.c_str()) != 0) {
            ok = false;
            err = "write: " + m.path;
            break;
        }
    }
    const std::map<std::string, Installed> before = records_;
    if (ok) {
        sync();
        records_[id] = record;
        if (!step()) return false;
        ok = save(err);  // from here on it is the new version
    }
    if (!ok) {
        records_ = before;
        undo(moves);
        finish();
        return false;
    }
    sync();
    if (!step()) return false;
    if (!keep.empty()) {
        Installed was = before.at(id);
        was.version = keep;
        // without the journal nobody takes back what goes out of backup/
        std::remove((dir_ + "/journal.json").c_str());
        sync();
        keepPrevious(id, was, moves);
    }
    finish();
    for (const Move& m : moves)
        if (m.drop) removeEmptyDirs(m.path);
    return true;
}

void Installer::undo(const std::vector<Move>& moves) {
    for (size_t n = moves.size(); n-- > 0;) {
        const std::string file = abs(moves[n].path);
        if (fileExistsOnDisk(backup(n))) {
            std::remove(file.c_str());
            std::rename(backup(n).c_str(), file.c_str());
        } else if (moves[n].isNew && !fileExistsOnDisk(stage(n))) {
            std::remove(file.c_str());
            removeEmptyDirs(moves[n].path);
        }
    }
    sync();
}

// The journal goes first: without it the rest is only litter.
void Installer::finish() {
    std::remove((dir_ + "/journal.json").c_str());
    sync();
    removeTree(dir_ + "/stage");
    removeTree(dir_ + "/backup");
}

void Installer::recover() {
    std::string text;
    if (!readFile(dir_ + "/journal.json", text)) return;
    Json root(cJSON_Parse(text.c_str()), cJSON_Delete);
    const std::string id = str(root.get(), "id");
    std::vector<Move> moves;
    std::set<std::string> fresh;
    cJSON* j = nullptr;
    cJSON_ArrayForEach(j, cJSON_GetObjectItemCaseSensitive(root.get(), "moves")) {
        Move m;
        m.path = str(j, "path");
        m.isNew = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j, "new"));
        m.drop = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j, "drop"));
        if (!installablePath(m.path, id)) {  // not written by the market: touch nothing
            finish();
            return;
        }
        if (!m.drop) fresh.insert(m.path);
        moves.push_back(m);
    }
    // installed.json is written after the last move: all moves done and the record naming exactly the new
    // files with the hash of the new program means that only the cleaning was left
    std::string records;
    readFile(dir_ + "/installed.json", records);
    Json r(cJSON_Parse(records.c_str()), cJSON_Delete);
    cJSON* record = cJSON_GetObjectItemCaseSensitive(r.get(), id.c_str());
    const std::vector<std::string> names = list(record, "files");
    std::string program;
    const bool committed = !moves.empty() && str(record, "version") == str(root.get(), "version") &&
                           std::set<std::string>(names.begin(), names.end()) == fresh &&
                           readFile(abs(str(record, "main")), program) &&
                           sha256Hex(program) == str(record, "main_sha256");
    bool allMoved = true;
    for (size_t n = 0; n < moves.size(); ++n)
        if (!moves[n].drop && fileExistsOnDisk(stage(n))) allMoved = false;
    if (!(committed && allMoved)) undo(moves);
    finish();
}

bool Installer::remove(const std::string& id, bool withData, std::string& err) {
    seen_.clear();
    recover();
    auto it = records_.find(id);
    if (it == records_.end()) {
        err = "not installed";
        return false;
    }
    const Installed r = it->second;
    if (validId(id)) removeTree(previousDir(id));
    // the main file last: until it is gone the application still counts as installed and can be removed again
    for (const std::string& f : r.files)
        if (f != r.main) {
            std::remove(abs(f).c_str());
            removeEmptyDirs(f);
        }
    if (fileExistsOnDisk(abs(r.main)) && std::remove(abs(r.main).c_str()) != 0) {
        err = "write: " + r.main;
        return false;
    }
    removeEmptyDirs(r.main);
    if (withData)
        for (const std::string& d : r.data) {
            if (isDir(abs(d)) && !isLink(abs(d))) removeTree(abs(d));
            else std::remove(abs(d).c_str());
        }
    const std::string share = "system/share/" + id;  // settings made there by the application itself
    if (withData && validId(id) && isDir(abs(share)) && !isLink(abs(share)) &&
        std::any_of(r.files.begin(), r.files.end(), [&](const std::string& f) { return startsWith(f, share + "/"); }))
        removeTree(abs(share));
    records_.erase(it);
    return save(err);
}

// The folders above file (relative) that are empty now, but never applications/, system/ or system/bin/.
void Installer::removeEmptyDirs(const std::string& file) const {
    std::string d = file;
    while ((d = parent(d)).find('/') != std::string::npos && d != "system/bin")
        if (rmdir(abs(d).c_str()) != 0) return;
}

void Installer::removeTree(const std::string& dir) const {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    std::vector<std::string> names;
    while (dirent* e = readdir(d)) {
        const std::string name = e->d_name;
        if (name != "." && name != "..") names.push_back(name);
    }
    closedir(d);
    for (const std::string& name : names) {
        const std::string path = dir + "/" + name;
        if (isDir(path) && !isLink(path)) removeTree(path);
        else std::remove(path.c_str());
    }
    rmdir(dir.c_str());
}

}  // namespace mk
