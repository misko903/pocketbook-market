#include <unistd.h>

#include "fsutil.h"
#include "helpers.h"
#include "installer.h"
#include "package.h"
#include "test.h"

namespace {

const std::string V1 = makeZip({{"notes.app", "program 1"}, {"notes/old.dat", "old"}, {"notes/same.dat", "a"}});
const std::string V2 = makeZip({{"notes.app", "program 2"}, {"notes/new.dat", "new"}, {"notes/same.dat", "b"}});

struct Reader {
    std::string root = tempReader(), err;
    mk::Installer in{root};
    Reader() { in.load(); }
    bool install(const mk::App& a, const std::string& zip) { return in.install(a, a.builds[0], zip, err); }
    std::string at(const std::string& p) const { return get(root + "/" + p); }
    bool hasV1() const {
        return at("applications/notes.app") == "program 1" && at("applications/notes/old.dat") == "old" &&
               at("applications/notes/same.dat") == "a" && at("applications/notes/new.dat") == "<none>";
    }
    bool hasV2() const {
        return at("applications/notes.app") == "program 2" && at("applications/notes/old.dat") == "<none>" &&
               at("applications/notes/same.dat") == "b" && at("applications/notes/new.dat") == "new";
    }
    bool hasNothing() const { return at("applications/notes.app") == "<none>" && !mk::isDir(root + "/applications/notes"); }
    bool clean() const {
        const std::string d = root + "/applications/market/data/";
        return get(d + "journal.json") == "<none>" && !mk::isDir(d + "stage") && !mk::isDir(d + "backup");
    }
};

bool unpacks(const std::string& zip, const std::string& to, std::string& err) {
    mk::App a = makeApp("1.0", zip, to);
    bool touched = false;
    bool ok = mk::unpack(zip, a, a.builds[0], [&](const std::string&, const std::string&) { return touched = true; }, err);
    CHECK(ok || !touched);  // a refused package hands over nothing
    return ok;
}

}  // namespace

TEST(package_refuses_bad_files) {
    std::string err;
    CHECK(unpacks(V1, "applications/", err));
    CHECK(unpacks(makeZip({{"applications/notes.app", "x"}, {"system/notes/a", "y"}}), "", err));
    for (const char* bad : {"../../etc/passwd", "a\\b", "market/market", "market.app", ".hidden"})
        CHECK(!unpacks(makeZip({{"notes.app", "x"}, {bad, "y"}}), "applications/", err));
    CHECK(!unpacks(makeZip({{"applications/notes.app", "x"}, {"system/config/desktop/view.json", "y"}}), "", err));
    CHECK(!unpacks(makeZip({{"notes.app", "x"}, {"NOTES.APP", "y"}}), "applications/", err));
    CHECK(!unpacks(makeZip({{"other.app", "x"}}), "applications/", err));
    CHECK(!unpacks("<html>error</html>", "applications/", err));
    CHECK(!unpacks("", "applications/", err));
    mk::App a = makeApp("1.0", V1);
    CHECK(!mk::unpack(V2, a, a.builds[0], [](const std::string&, const std::string&) { return true; }, err));
    CHECK_EQ(err, "package: not the approved file");
}

TEST(package_as_tar_gz) {
    std::string err;
    const std::string tar = makeTarGz({{"./notes.app", "program 1"}, {"notes/old.dat", "old"}, {"notes/same.dat", "a"}});
    Reader r;
    CHECK(r.install(makeApp("1.0", tar), tar));
    CHECK(r.hasV1());
    CHECK(!unpacks(makeTarGz({{"notes.app", "x"}, {"../../etc/passwd", "y"}}), "applications/", err));
    CHECK(!unpacks(makeTarGz({{"notes.app", "x"}}, '2'), "applications/", err));  // a link
    CHECK(!unpacks(tar.substr(0, tar.size() - 1), "applications/", err));
    CHECK(!unpacks(tar.substr(0, 30), "applications/", err));
    CHECK(!unpacks(tar.substr(0, 5), "applications/", err));
}

TEST(part_of_a_package) {
    const std::string zip = makeZip({{"README.md", "text"}, {"notes-1.0/apps/notes.app", "program"},
                                     {"notes-1.0/apps/notes/a", "a"}, {"notes-1.0/install.sh", "x"}});
    mk::App a = makeApp("1.0", zip);
    a.builds[0].from = "notes-1.0/apps/";
    Reader r;
    CHECK(r.install(a, zip));
    CHECK_EQ(r.at("applications/notes.app"), "program");
    CHECK_EQ(r.at("applications/notes/a"), "a");
    CHECK_EQ(r.at("applications/install.sh"), "<none>");
    CHECK_EQ(r.at("applications/README.md"), "<none>");
    a.builds[0].from = "notes-1.0/apps/notes.app";  // one file
    Reader one;
    CHECK(one.install(a, zip));
    CHECK_EQ(one.at("applications/notes.app"), "program");
    CHECK_EQ(one.at("applications/notes/a"), "<none>");
    a.builds[0].from = "elsewhere/";
    CHECK(!one.install(a, zip));
    CHECK_EQ(one.at("applications/notes.app"), "program");
}

TEST(folder_in_system_share) {
    const std::string zip = makeZip({{"applications/notes.app", "program"}, {"system/share/notes/bin/notes", "x"}});
    const mk::App a = makeApp("1.0", zip, "");
    Reader r;
    put(r.root + "/system/share/firmware/a", "firmware");
    CHECK(r.install(a, zip));
    put(r.root + "/system/share/notes/password", "p");
    CHECK(r.in.remove("notes", false, r.err));
    CHECK_EQ(r.at("system/share/notes/bin/notes"), "<none>");
    CHECK_EQ(r.at("system/share/notes/password"), "p");
    CHECK(r.install(a, zip));
    CHECK(r.in.remove("notes", true, r.err));
    CHECK_EQ(r.at("system/share/notes/password"), "<none>");
    CHECK_EQ(r.at("system/share/firmware/a"), "firmware");
}

TEST(package_with_launcher) {
    const std::string program = "\x7f" "ELF program";
    mk::App a = makeApp("1.0", program, "");
    a.main = "applications/notes/notes";
    a.builds[0].zip = false;
    a.builds[0].launcher = true;
    Reader r;
    CHECK(r.install(a, program));
    CHECK_EQ(r.at("applications/notes/notes"), program);
    CHECK(r.at("applications/notes.app").find("execstack=2") != std::string::npos);
    CHECK(r.at("applications/notes.app").find("exec /mnt/ext1/applications/notes/notes") != std::string::npos);
    CHECK_EQ(access((r.root + "/applications/notes/notes").c_str(), X_OK), 0);
}

TEST(zip_with_launcher) {
    const std::string zip = makeZip({{"Notes.app", "program"}, {"notes/help.txt", "h"}});
    mk::App a = makeApp("1.0", zip);
    a.main = "applications/Notes.app";
    a.builds[0].launcher = true;
    a.builds[0].program = "Notes.app";
    Reader r;
    CHECK(r.install(a, zip));
    CHECK_EQ(r.at("applications/notes/notes"), "program");
    CHECK_EQ(r.at("applications/notes/help.txt"), "h");
    CHECK(r.at("applications/notes.app").find("exec ") != std::string::npos);
    CHECK_EQ(r.at("applications/Notes.app"), "<none>");
    CHECK(r.in.state(a) == mk::State::Installed);
    a.builds[0].program = "missing";
    CHECK(!r.install(a, zip));
    CHECK_EQ(r.at("applications/notes/notes"), "program");
}

TEST(install_update_remove) {
    Reader r;
    mk::App one = makeApp("1.0", V1), two = makeApp("2.0", V2);
    CHECK(r.in.state(one) == mk::State::None);
    CHECK(r.install(one, V1));
    CHECK(r.hasV1() && r.clean());
    CHECK(r.in.state(one) == mk::State::Installed);
    CHECK(r.in.state(two) == mk::State::Update);
    mk::Installer again(r.root);  // after a restart
    again.load();
    CHECK(again.state(two) == mk::State::Update);
    put(r.root + "/system/config/notes/settings", "mine");
    CHECK(r.install(two, V2));
    CHECK(r.hasV2() && r.clean());
    CHECK(r.in.remove("notes", false, r.err));
    CHECK(r.hasNothing());
    CHECK(mk::isDir(r.root + "/applications"));
    CHECK_EQ(r.at("system/config/notes/settings"), "mine");
    CHECK(r.install(two, V2));
    CHECK(r.in.remove("notes", true, r.err));
    CHECK_EQ(r.at("system/config/notes/settings"), "<none>");
    CHECK(!r.in.remove("notes", true, r.err));
}

// The power goes at every single change of the disk in turn.
TEST(install_survives_a_power_cut) {
    for (bool update : {false, true}) {
        bool finished = false;
        for (int cut = 0; !finished; ++cut) {
            Reader r;
            mk::App one = makeApp("1.0", V1), two = makeApp("2.0", V2);
            if (update) CHECK(r.install(one, V1));
            int left = cut;
            r.in.beforeStep = [&] { return left-- > 0; };
            finished = r.install(two, V2);
            mk::Installer after(r.root);
            after.load();
            const bool isNew = r.hasV2(), isOld = update ? r.hasV1() : r.hasNothing();
            CHECK(isNew || isOld);
            CHECK(r.clean());
            CHECK(after.state(two) == (isNew ? mk::State::Installed : update ? mk::State::Update : mk::State::None));
            if (cut > 50) break;
        }
        CHECK(finished);
    }
}

TEST(install_conflict_with_another_app) {
    Reader r;
    CHECK(r.install(makeApp("1.0", V1), V1));
    const std::string zip = makeZip({{"other.app", "x"}, {"Notes/SAME.dat", "stolen"}});
    mk::App other = makeApp("1.0", zip);
    other.id = "other";
    other.main = "applications/other.app";
    CHECK(!r.install(other, zip));
    CHECK_EQ(r.err, "conflict: notes");
    CHECK(r.hasV1() && r.clean());
    CHECK_EQ(r.at("applications/other.app"), "<none>");
}

TEST(app_that_updated_itself_or_was_copied) {
    Reader r;
    mk::App one = makeApp("1.0", V1), two = makeApp("2.0", V2);
    CHECK(r.install(one, V1));
    put(r.root + "/applications/notes.app", "program 3");
    CHECK(r.in.state(two) == mk::State::Changed);
    CHECK(r.install(two, V2));  // wanted by the user: replaced
    CHECK(r.hasV2());
    Reader m;
    put(m.root + "/applications/notes.app", "by hand");
    CHECK(m.in.state(one) == mk::State::Manual);
    CHECK(m.install(one, V1));
    CHECK(m.hasV1());
    CHECK(m.in.state(one) == mk::State::Installed);
}

TEST(damaged_records_touch_nothing) {
    Reader r;
    put(r.root + "/Books/book.epub", "book");
    put(r.root + "/applications/market/data/journal.json", R"({"id":"notes","moves":[{"path":"../Books/book.epub","new":true}]})");
    put(r.root + "/applications/market/data/installed.json",
        R"({"notes":{"version":"1","main":"applications/notes.app","files":["Books/book.epub"],"data":["Books"]}})");
    put(r.root + "/applications/notes.app", "x");
    r.in.load();
    CHECK(r.in.remove("notes", true, r.err));
    CHECK_EQ(r.at("Books/book.epub"), "book");
    put(r.root + "/applications/market/data/installed.json", "{broken");
    put(r.root + "/applications/market/data/journal.json", "{broken");
    r.in.load();
    CHECK(r.in.installed().empty());
    CHECK(r.clean());
}

TEST(version_on_the_reader_counts) {
    const std::string z(1, '\0'), elf = "\x7f" "ELF";
    auto program = [&](const std::string& v) { return elf + z + "11.0.2" + z + "text 9.9.9" + z + v + z; };
    const std::string zip = makeZip({{"brogue.app", "#!/bin/sh"}, {"brogue/brogue", "#!/bin/sh"}, {"brogue/brogue-allwinner", program("0.3.9")},
                                     {"brogue/brogue-rk3566", program("0.3.9")}});
    auto at = [&](const std::string& v) {
        mk::App a = makeApp(v, zip);
        a.id = "brogue";
        a.main = "applications/brogue/brogue";
        return a;
    };
    const std::string dir = "/applications/brogue/";
    Reader r;
    CHECK(r.install(at("0.3.9"), zip));
    CHECK(r.in.state(at("0.3.10")) == mk::State::Update);
    // it has updated itself, and only the program it runs; the script, its main file, is the same
    put(r.root + dir + "brogue-allwinner", program("v0.3.10"));
    CHECK(r.in.state(at("0.3.10")) == mk::State::Update);  // still the earlier look
    r.in.lookAgain();
    CHECK(r.in.state(at("0.3.10")) == mk::State::Installed);
    CHECK(r.in.state(at("0.3.11")) == mk::State::Update);
    CHECK_EQ(r.in.version(at("0.3.11")), "0.3.10");
    CHECK(r.in.state(at("0.3.9")) == mk::State::Changed);  // newer than in the catalogue: not an update
    put(r.root + dir + "brogue-allwinner", program("0.3.8"));  // an older one copied over USB
    put(r.root + dir + "brogue-rk3566", program("0.3.8"));
    r.in.lookAgain();
    CHECK(r.in.state(at("0.3.9")) == mk::State::Update);
    CHECK_EQ(r.in.version(at("0.3.9")), "0.3.8");
    put(r.root + dir + "brogue-allwinner", "damaged");
    put(r.root + dir + "brogue-rk3566", "damaged");
    r.in.lookAgain();
    CHECK(r.in.state(at("0.3.9")) == mk::State::Installed);  // no version to read: the record

    Reader m;  // without the market
    put(m.root + dir + "brogue", program("0.3.4"));
    CHECK(m.in.state(at("0.3.9")) == mk::State::Update);
    CHECK(m.in.state(at("0.3.4")) == mk::State::Manual);

    // an application of somebody else: only a known version is recognised
    const std::string other = makeZip({{"notes.app", "#!/bin/sh"}, {"notes/git-rev", "v1.0.0\n"}});
    mk::App one = makeApp("1.0.0", other), two = makeApp("1.1.0", other), three = makeApp("1.2.0", other);
    Reader o;
    CHECK(o.install(one, other));
    CHECK(o.in.state(two) == mk::State::Update);
    put(o.root + "/applications/notes/git-rev", "v1.1.0\n");
    o.in.lookAgain();
    CHECK(o.in.state(two) == mk::State::Installed);
    CHECK_EQ(o.in.version(two), "1.1.0");
    CHECK(o.in.state(three) == mk::State::Update);
}
