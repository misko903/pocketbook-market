#include "package.h"

#include <cstdlib>
#include <set>
#include <vector>

#include "miniz.h"
#include "miniz_tinfl.h"
#include "miniz_zip.h"
#include "safepath.h"
#include "sha256.h"
#include "util.h"

namespace mk {

namespace {

const unsigned long long MAX_FILE = 64ULL * 1024 * 1024, MAX_TOTAL = 192ULL * 1024 * 1024;
const unsigned MAX_FILES = 3000;

struct Entry {
    unsigned index;    // zip
    size_t start;      // tar
    std::string path;  // in the package
    size_t size;
    bool link;
};

// The files of a zip or a .tar.gz.
class Archive {
public:
    explicit Archive(const std::string& data) {
        mz_zip_zero_struct(&z_);
        if (data.compare(0, 3, "\x1f\x8b\x08") == 0) {
            if (!gunzip(data)) err_ = "package: damaged";
            else readTar();
            return;
        }
        zip_ = mz_zip_reader_init_mem(&z_, data.data(), data.size(), 0) != 0;
        if (zip_) readZip();
        else err_ = "package: not a zip file";
    }
    ~Archive() {
        if (zip_) mz_zip_reader_end(&z_);
    }
    Archive(const Archive&) = delete;
    Archive& operator=(const Archive&) = delete;

    const std::string& error() const { return err_; }
    const std::vector<Entry>& entries() const { return entries_; }
    bool extract(const Entry& e, std::string& content) {
        if (!zip_) {
            content = tar_.substr(e.start, e.size);
            return true;
        }
        content.assign(e.size, '\0');
        return !e.size || mz_zip_reader_extract_to_mem(&z_, e.index, &content[0], content.size(), 0);
    }

private:
    void readZip() {
        const unsigned count = mz_zip_reader_get_num_files(&z_);
        if (count > MAX_FILES) err_ = "package: too many files";
        for (unsigned i = 0; i < count && err_.empty(); ++i) {
            mz_zip_archive_file_stat st;
            if (!mz_zip_reader_file_stat(&z_, i, &st)) {
                err_ = "package: damaged";
            } else if (!st.m_is_directory) {
                const bool link = (st.m_external_attr >> 16 & 0170000) == 0120000;  // a symbolic link made on Unix
                if (st.m_uncomp_size > MAX_FILE) err_ = "package: too big";
                else entries_.push_back({i, 0, st.m_filename, static_cast<size_t>(st.m_uncomp_size), link});
            }
        }
    }

    bool gunzip(const std::string& data) {
        if (data.size() < 18) return false;
        const unsigned flags = static_cast<unsigned char>(data[3]);
        size_t at = 10;
        if (flags & 4) at += 2 + byte(data, 10) + byte(data, 11) * 256;
        for (unsigned text : {8u, 16u})  // the name of the file, a comment
            if (flags & text) {
                at = data.find('\0', at);
                if (at == std::string::npos) return false;
                ++at;
            }
        if (flags & 2) at += 2;
        if (at + 8 > data.size()) return false;
        size_t in = data.size() - 8 - at;
        const int ok = tinfl_decompress_mem_to_callback(data.data() + at, &in, [](const void* p, int n, void* out) -> int {
            auto* tar = static_cast<std::string*>(out);
            if (tar->size() + static_cast<size_t>(n) > MAX_TOTAL) return 0;
            tar->append(static_cast<const char*>(p), static_cast<size_t>(n));
            return 1;
        }, &tar_, 0);
        const size_t end = data.size() - 4;
        const size_t size = byte(data, end) | byte(data, end + 1) << 8 | byte(data, end + 2) << 16 | byte(data, end + 3) << 24;
        return ok == 1 && size == tar_.size();  // the hash of the whole package was checked before
    }

    static size_t byte(const std::string& s, size_t i) { return i < s.size() ? static_cast<unsigned char>(s[i]) : 0; }

    void readTar() {
        for (size_t at = 0; at + 512 <= tar_.size() && tar_[at];) {
            auto field = [&](size_t offset, size_t length) {
                const std::string f = tar_.substr(at + offset, length);
                return f.substr(0, f.find('\0'));
            };
            const std::string octal = trim(field(124, 12));
            if (octal.empty() || octal.size() > 11 || octal.find_first_not_of("01234567") != std::string::npos) break;
            const size_t size = static_cast<size_t>(std::strtoull(octal.c_str(), nullptr, 8));
            const char type = tar_[at + 156];
            std::string path = field(0, 100);
            if (tar_.compare(at + 257, 5, "ustar") == 0 && tar_[at + 262] == '\0' && tar_[at + 345]) path = field(345, 155) + "/" + path;
            if (startsWith(path, "./")) path.erase(0, 2);
            at += 512;
            if (size > MAX_FILE || size > tar_.size() - at) break;
            if (type != '5') {
                // a link, or a long name in a record of its own: nothing the market would install
                entries_.push_back({0, at, path, size, type != '0' && type != '\0'});
                if (entries_.size() > MAX_FILES) {
                    err_ = "package: too many files";
                    return;
                }
            }
            at += (size + 511) / 512 * 512;
            if (at >= tar_.size() || !tar_[at]) return;
        }
        err_ = "package: damaged";
    }

    mz_zip_archive z_;
    bool zip_ = false;
    std::string tar_, err_;
    std::vector<Entry> entries_;
};

// Applies "from" of the build; false when the file is not wanted.
bool wanted(const std::string& from, std::string& path) {
    if (from.empty()) return true;
    if (from.back() != '/') {
        if (path != from) return false;
        path.erase(0, path.find_last_of('/') + 1);
        return true;
    }
    if (!startsWith(path, from)) return false;
    path.erase(0, from.size());
    return true;
}

}  // namespace

std::string besideBooks(const std::string& path) {
    if (!startsWith(path, "applications/")) return path;
    const size_t dot = path.find_last_of('.'), slash = path.find_last_of('/');
    if (dot == std::string::npos || dot < slash) return path;
    const std::string low = toLower(path), end = low.substr(dot + 1), name = low.substr(slash + 1);
    if (end != "txt" && end != "html" && end != "htm" && end != "rtf" && end != "pdf") return path;
    // a licence is known by its folder too: licenses/GPL-3.0.txt
    bool paper = low.find("license") != std::string::npos || low.find("licence") != std::string::npos;
    for (const char* word : {"copying", "notice", "readme", "changelog", "ofl"})
        paper = paper || name.compare(0, std::string(word).size(), word) == 0;
    paper = paper || name.find("notices.") != std::string::npos || name.find("-ofl.") != std::string::npos;
    return paper ? path.substr(0, dot) + "-" + path.substr(dot + 1) : path;
}

std::string launcherScript(const std::string& id) {
    return "#!/bin/sh\n"
           "# Firmware 6.11 and newer refuses libinkview.so (executable stack) in other than its own applications.\n"
           "export GLIBC_TUNABLES=\"${GLIBC_TUNABLES}${GLIBC_TUNABLES:+:}glibc.rtld.execstack=2\"\n"
           "exec /mnt/ext1/applications/" + id + "/" + id + " \"$@\"\n";
}

bool unpack(const std::string& data, const App& app, const Build& build,
            const std::function<bool(const std::string&, const std::string&)>& sink, std::string& err) {
    if (static_cast<long long>(data.size()) != build.size || sha256Hex(data) != build.sha256) {
        err = "package: not the approved file";
        return false;
    }
    err.clear();
    if (!build.zip) {
        if (!build.launcher) return sink(build.to, data);
        return sink("applications/" + app.id + "/" + app.id, data) &&
               sink("applications/" + app.id + ".app", launcherScript(app.id));
    }
    Archive archive(data);
    err = archive.error();
    if (!err.empty()) return false;
    std::vector<Entry> entries;
    std::set<std::string> seen;
    unsigned long long total = 0;
    bool hasMain = false;
    const std::string launcher = "applications/" + app.id + ".app";
    if (build.launcher) seen.insert(toLower(launcher));  // the package must not bring its own
    for (Entry e : archive.entries()) {
        if (!wanted(build.from, e.path)) continue;
        const bool program = build.launcher && build.program == e.path;
        e.path = program ? mainFile(app, build) : besideBooks(build.to + e.path);
        if (e.link || !installablePath(e.path, app.id) || !seen.insert(toLower(e.path)).second) {
            err = "package: file not allowed: " + e.path;
            return false;
        }
        total += e.size;
        if (total > MAX_TOTAL) {
            err = "package: too big";
            return false;
        }
        hasMain = hasMain || e.path == mainFile(app, build);
        entries.push_back(e);
    }
    if (!hasMain) {
        err = "package: " + mainFile(app, build) + " is missing";
        return false;
    }
    for (const Entry& e : entries) {
        std::string content;
        if (!archive.extract(e, content)) {
            err = "package: damaged: " + e.path;
            return false;
        }
        if (!sink(e.path, content)) return false;
    }
    if (build.launcher) return sink(launcher, launcherScript(app.id));
    return true;
}

}  // namespace mk
