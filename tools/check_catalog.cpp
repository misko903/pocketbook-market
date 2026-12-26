// Reads catalog.json as the reader does and takes the downloaded packages apart, without installing them.
// check_catalog catalog.json [<app id> <number of its build> <file>]... [--shots <file>...]
// check_catalog catalog.json --own own.json   (with own.json.minisig next to it, by the key of the robot in the market)
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>

#include "appicon.h"
#include "catalog.h"
#include "fsutil.h"
#include "package.h"
#include "picture.h"
#include "util.h"

int main(int argc, char** argv) {
    std::string json, err;
    mk::Catalog c;
    if (argc < 2 || !mk::readFile(argv[1], json) || !mk::parseCatalog(json, c, err)) {
        std::cerr << "refused: " << err << "\n";
        return 1;
    }
    if (argc == 4 && std::string(argv[2]) == "--own") {
        const std::vector<std::string> keys = {
#include "robot_key.inc"
        };
        std::string own, sig;
        if (!mk::readFile(argv[3], own) || !mk::readFile(std::string(argv[3]) + ".minisig", sig) ||
            !mk::addOwnUpdates(own, sig, keys, 0, c, err)) {
            std::cerr << "refused: " << err << "\n";
            return 1;
        }
        std::cout << "ok      own updates " << c.ownSerial << "\n";
        return 0;
    }
    std::set<std::string> owners;
    int bad = 0;
    const int shots = static_cast<int>(std::find(argv + 2, argv + argc, std::string("--shots")) - argv);
    for (int i = shots + 1; i < argc; ++i) {
        std::string file;
        mk::Picture p;
        if (mk::readFile(argv[i], file) && mk::decodePicture(file, p)) continue;
        std::cout << "REFUSED " << argv[i] << "\n";
        ++bad;
    }
    for (int i = 2; i + 2 < shots; i += 3) {
        const mk::App* app = c.find(argv[i]);
        const size_t n = static_cast<size_t>(std::atoi(argv[i + 1]));
        if (!app || n >= app->builds.size()) return 1;
        const mk::Build& build = app->builds[n];
        std::string data;
        std::set<std::string> files;
        // one package for all readers has programs for both platforms; at least one must be for this one
        const bool common = std::count_if(app->builds.begin(), app->builds.end(),
                                          [&](const mk::Build& b) { return b.sha256 == build.sha256; }) > 1;
        bool fits = !common;
        bool ok = mk::readFile(argv[i + 2], data) &&
                  mk::unpack(data, *app, build, [&](const std::string& path, const std::string& content) {
                      files.insert(path);
                      // soft-float and hard-float programs do not run on each other's readers
                      if (content.compare(0, 4, "\x7f" "ELF") == 0 && content.size() > 40) {
                          const bool hard = content[37] & 4, soft = content[37] & 2;
                          if (!hard && !soft) return err.empty();  // some libraries do not say
                          if (hard == (build.platform == "rk3566")) fits = true;
                          else if (!common) err = path + " is for another platform";
                      }
                      return err.empty();
                  }, err);
        if (ok && !fits) {
            ok = false;
            err = "no program for " + build.platform;
        }
        for (const mk::MenuItem& m : app->menu)
            for (const std::string& f : {m.path, m.icon, m.iconFocused})
                if (ok && !f.empty() && !files.count(f)) {
                    ok = false;
                    err = "menu: " + f + " is not in the package";
                }
        for (const std::string& f : files)
            if (n == 0 && !owners.insert(mk::toLower(f)).second) {
                ok = false;
                err = f + " belongs to two applications";
            }
        if (ok && mk::decodeIcon(app->icon).empty()) {
            ok = false;
            err = "icon";
        }
        std::cout << (ok ? "ok      " : "REFUSED ") << app->id << " " << app->version << " (" << files.size()
                  << " files) " << err << "\n";
        bad += !ok;
        err.clear();
    }
    return bad ? 1 : 0;
}
