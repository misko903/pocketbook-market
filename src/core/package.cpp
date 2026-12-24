#include "package.h"

#include <set>

#include "miniz.h"
#include "miniz_zip.h"
#include "safepath.h"
#include "sha256.h"
#include "util.h"

namespace mk {

namespace {

const unsigned long long MAX_FILE = 64ULL * 1024 * 1024, MAX_TOTAL = 192ULL * 1024 * 1024;
const unsigned MAX_FILES = 3000;

struct Zip {
    mz_zip_archive z;
    bool open;
    explicit Zip(const std::string& data) {
        mz_zip_zero_struct(&z);
        open = mz_zip_reader_init_mem(&z, data.data(), data.size(), 0) != 0;
    }
    ~Zip() {
        if (open) mz_zip_reader_end(&z);
    }
};

struct Entry {
    unsigned index;
    std::string path;
    size_t size;
};

}  // namespace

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
    Zip zip(data);
    if (!zip.open) {
        err = "package: not a zip file";
        return false;
    }
    std::vector<Entry> entries;
    std::set<std::string> seen;
    unsigned long long total = 0;
    bool hasMain = false;
    const std::string launcher = "applications/" + app.id + ".app";
    if (build.launcher) seen.insert(toLower(launcher));  // the package must not bring its own
    const unsigned count = mz_zip_reader_get_num_files(&zip.z);
    if (count > MAX_FILES) {
        err = "package: too many files";
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip.z, i, &st)) {
            err = "package: damaged";
            return false;
        }
        if (st.m_is_directory) continue;
        const bool program = build.launcher && build.program == st.m_filename;
        const std::string path = program ? mainFile(app, build) : build.to + st.m_filename;
        const bool link = (st.m_external_attr >> 16 & 0170000) == 0120000;  // a symbolic link made on Unix
        if (link || !installablePath(path, app.id) || !seen.insert(toLower(path)).second) {
            err = "package: file not allowed: " + path;
            return false;
        }
        total += st.m_uncomp_size;
        if (st.m_uncomp_size > MAX_FILE || total > MAX_TOTAL) {
            err = "package: too big";
            return false;
        }
        hasMain = hasMain || path == mainFile(app, build);
        entries.push_back({i, path, static_cast<size_t>(st.m_uncomp_size)});
    }
    if (!hasMain) {
        err = "package: " + mainFile(app, build) + " is missing";
        return false;
    }
    for (const Entry& e : entries) {
        std::string content(e.size, '\0');
        if (e.size && !mz_zip_reader_extract_to_mem(&zip.z, e.index, &content[0], content.size(), 0)) {
            err = "package: damaged: " + e.path;
            return false;
        }
        if (!sink(e.path, content)) return false;
    }
    if (build.launcher) return sink(launcher, launcherScript(app.id));
    return true;
}

}  // namespace mk
