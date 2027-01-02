#include "catalog.h"
#include "i18n.h"
#include "qr.h"
#include "view.h"
#include "fsutil.h"
#include "helpers.h"
#include "safepath.h"
#include "sha256.h"
#include "test.h"

namespace {

const std::string HASH(64, 'a');

std::string app(const std::string& id, const std::string& extra = "", const std::string& build = "") {
    return R"({"id":")" + id + R"(","version":"1.2.0","license":"MIT","category":"tools","name":{"en":"App","sk":"Appka"},)" +
           R"("summary":{"en":"s"},"main":"applications/)" + id + R"(.app","tested":["634"],)" + extra +
           R"("builds":[{"platform":"allwinner","min_firmware":"6.8","url":"https://x/y.zip","size":10,"kind":"zip",)" +
           R"("to":"applications/","sha256":")" + HASH + "\"" + build + "}]}";
}

std::string catalog(const std::string& apps, int serial = 3) {
    return R"({"format":1,"serial":)" + std::to_string(serial) + R"(,"apps":[)" + apps + "]}";
}

bool parses(const std::string& json) {
    mk::Catalog c;
    std::string err;
    return mk::parseCatalog(json, c, err);
}

}  // namespace

TEST(catalog_reads_an_app) {
    mk::Catalog c;
    std::string err;
    CHECK(mk::parseCatalog(catalog(app("notes", R"("data":["system/config/notes"],)")), c, err));
    CHECK_EQ(err, "");
    CHECK_EQ(c.serial, 3);
    CHECK_EQ(c.apps.size(), 1u);
    const mk::App* a = c.find("notes");
    CHECK(a && a->builds[0].to == "applications/");
    CHECK_EQ(mk::pick(a->name, "sk"), "Appka");
    CHECK_EQ(mk::pick(a->name, "cs"), "App");
}

TEST(languages_of_an_app) {
    auto shown = [](const std::string& field, const char* lang, size_t max) {
        mk::Catalog c;
        std::string err;
        CHECK(mk::parseCatalog(catalog(app("notes", field)), c, err));
        const mk::Languages l = mk::languageNames(c.find("notes")->languages, lang, max);
        return l.own + "|" + l.others;
    };
    const std::string some = R"("languages":["de","en","ka","sk"],)";
    CHECK_EQ(shown(some, "sk", 2), "Slovenčina|English, Deutsch +1");
    CHECK_EQ(shown(some, "de", 1), "Deutsch|English +2");
    CHECK_EQ(shown(some, "it", 2), "|English, Deutsch +2");
    CHECK_EQ(shown(R"("languages":["sk"],)", "sk", 2), "Slovenčina|");
    CHECK_EQ(shown(R"("languages":["ka"],)", "sk", 2), "|+1");
    CHECK_EQ(shown("", "sk", 2), "|");
    CHECK_EQ(shown(R"("languages":"en",)", "sk", 2), "|");  // a wrong one refuses nothing
}

TEST(catalog_refuses_bad_entries) {
    CHECK(!parses(""));
    CHECK(!parses("[]"));
    CHECK(!parses(R"({"format":2,"serial":1,"apps":[]})"));
    CHECK(!parses(catalog(app("notes") + "," + app("notes"))));
    CHECK(!parses(catalog(app("../x"))));
    CHECK(!parses(catalog(app("market2", R"("data":["system/config"],)"))));
    CHECK(!parses(catalog(app("notes", R"("data":["system/config/desktop"],)"))));
    CHECK(!parses(catalog(app("notes", R"("data":["Books"],)"))));
    std::string http = catalog(app("notes"));
    http.replace(http.find("https://"), 8, "http://");
    CHECK(!parses(http));
    std::string to = catalog(app("notes"));
    to.replace(to.find("applications/\",\"sha"), 13, "system/config/desktop/");
    CHECK(!parses(to));
}

TEST(paths_an_app_may_use) {
    CHECK(mk::installablePath("applications/a.app", "a"));
    CHECK(mk::installablePath("applications/eigene/daten/karten/Märchen und Sagen.txt", "a"));
    CHECK(mk::installablePath("system/inkrss/feeds.txt", "a"));
    for (const char* p : {"applications", "applications/../system/x", "/applications/a.app", "applications//a", "books/a.epub",
                          "applications/a\\b", "applications/.hidden", "system/config/desktop/view.json",
                          "System/Config/global.cfg", "system/bin/x", "system/a.txt", "applications/market/market",
                          "Applications/MARKET.app", "applications/a ", "applications/a:b"})
        CHECK(!mk::installablePath(p, "a"));
    CHECK(mk::installablePath("applications/market/market", "market"));
    CHECK(mk::installablePath("system/bin/koreader.app", "koreader"));  // part of its package
    CHECK(!mk::installablePath("system/bin/koreader.app", "a"));
    CHECK(!mk::installablePath("system/bin/other.app", "koreader"));
    CHECK(mk::installablePath("system/bin/cr3-pb.app", "cr3"));
    CHECK(!mk::installablePath("system/bin/cr3-pb.app", "koreader"));
    CHECK(!mk::installablePath("system/bin/other.app", "cr3"));
    // a hidden folder and a folder in system/share only with the id of the application
    CHECK(mk::installablePath("applications/.notes/bin/notes", "notes"));
    CHECK(mk::installablePath("system/share/notes/bin/notes", "notes"));
    for (const char* p : {"applications/.other/a", "applications/.notes", "applications/.notes/", "applications/.notes/../a",
                          "applications/.notes/.a", "system/share/notes", "system/share/other/a", "system/share/a.txt"})
        CHECK(!mk::installablePath(p, "notes"));
    CHECK(!mk::installablePath("applications/.market/a", "market"));
    CHECK(mk::removableData("system/inkrss"));
    CHECK(mk::removableData("system/config/pocketdeck"));
    CHECK(mk::removableData("applications/ABSClient"));
    for (const char* p : {"system", "system/config", "system/config/market", "system/fonts", "applications/icons", "applications/market", "applications/x.app", "Notes",
                          "system/config/books"})
        CHECK(!mk::removableData(p));
}

TEST(device_from_software_version) {
    mk::Device d = mk::deviceFrom("allwinner", "U634.6.10.3425");
    CHECK_EQ(d.model, "634");
    CHECK_EQ(d.firmware, "6.10.3425");
    CHECK_EQ(mk::deviceFrom("allwinner", "U743k3.6.10.2854").model, "743k3");
    CHECK_EQ(mk::deviceFrom("allwinner", "6.5.1").firmware, "6.5.1");
    CHECK_EQ(mk::deviceFrom("allwinner", "?").firmware, "");
    CHECK_EQ(mk::deviceFrom("allwinner", "").model, "");
}

TEST(readers) {
    mk::setLang("en");
    mk::App a;
    auto add = [&](const char* platform, const char* low, const char* high) {
        mk::Build b;
        b.platform = platform;
        b.minFirmware = low;
        b.maxFirmware = high;
        a.builds.push_back(b);
    };
    CHECK_EQ(mk::readersText(a, "allwinner"), "");
    add("allwinner", "6.10", "6.10");
    CHECK_EQ(mk::readersText(a, "allwinner"), "For: Verse, Era, InkPad 4 and most others · firmware 6.10");
    add("allwinner", "6.8", "6.9");
    CHECK_EQ(mk::readersText(a, "rk3566"), "For: Verse, Era, InkPad 4 and most others · firmware 6.8 – 6.10");
    add("rk3566", "", "");
    CHECK_EQ(mk::readersText(a, "rk3566"), "For: all readers");
    CHECK_EQ(mk::readersText(a, "allwinner"), "For: all readers · firmware 6.8 – 6.10");
    a.builds.assign(1, a.builds[2]);
    a.builds[0].maxFirmware = "6.12";
    CHECK_EQ(mk::readersText(a, "rk3566"), "For: InkPad One, Verta, PocketBook Q · firmware up to 6.12");

    const mk::Device verta = mk::deviceFrom("rk3566", "U635.6.12.1004"), era = mk::deviceFrom("allwinner", "U700.6.10.1");
    add("allwinner", "", "");
    a.confirmed = {{"634", 1}};
    CHECK(!mk::compatibility(a, verta).similar);
    CHECK_EQ(mk::fitText(mk::compatibility(a, era)), "Should work, confirmed on a similar model");
    a.tested = {"1030"};
    CHECK(mk::compatibility(a, verta).similar);
    a.confirmed["700"] = 1;
    CHECK_EQ(mk::fitText(mk::compatibility(a, era)), "Tested on your model");
    a.confirmedFirmware["700"] = {"6.1", "6.8"};
    CHECK_EQ(mk::fitText(mk::compatibility(a, era)), "Tested on your model with firmware 6.8");
    a.confirmedFirmware["700"].push_back("6.10");
    CHECK_EQ(mk::fitText(mk::compatibility(a, era)), "Tested on your model");
}

TEST(versions) {
    CHECK_EQ(mk::compareVersions("6.10", "6.9"), 1);
    CHECK_EQ(mk::compareVersions("v1.2", "1.2.0"), 0);
    CHECK_EQ(mk::compareVersions("1.2.0", "1.10"), -1);
    CHECK_EQ(mk::compareVersions("20251102", "20260523"), -1);
}

TEST(compatibility_of_a_reader) {
    mk::Catalog c;
    std::string err;
    CHECK(mk::parseCatalog(catalog(app("notes", "", R"(,"max_firmware":"6.10")")), c, err));
    const mk::App& a = c.apps[0];
    auto on = [&](const char* platform, const char* fw) { return mk::compatibility(a, mk::deviceFrom(platform, fw)); };
    CHECK(on("allwinner", "U634.6.10.3425").fit == mk::Fit::Tested);
    CHECK(on("allwinner", "U700.6.8.1").fit == mk::Fit::Likely);
    CHECK(on("allwinner", "U700.6.8.1").build == &a.builds[0]);
    CHECK(on("allwinner", "U634.6.5.1").why == mk::Why::FirmwareOld);
    CHECK_EQ(on("allwinner", "U634.6.5.1").firmware, "6.8");
    CHECK(on("allwinner", "U632.6.11.2001").why == mk::Why::FirmwareNew);
    CHECK(on("rk3566", "U1030.6.11.1").why == mk::Why::Platform);
    CHECK(on("rk3566", "U1030.6.11.1").build == nullptr);
    CHECK(on("allwinner", "").fit == mk::Fit::Likely);
}

TEST(lists_offer_what_runs_on_the_reader) {
    mk::Catalog c;
    std::string err;
    CHECK(mk::parseCatalog(catalog(app("notes", "", R"(,"max_firmware":"6.10")")), c, err));
    auto on = [&](const char* fw) { return mk::compatibility(c.apps[0], mk::deviceFrom("allwinner", fw)); };
    auto row = [&](mk::State s, const char* fw) { return mk::rowText(c.apps[0], s, on(fw), "en"); };
    mk::setLang("en");
    CHECK(mk::offered(mk::State::None, on("U634.6.10.1")));
    CHECK(!mk::offered(mk::State::None, on("U634.6.11.1")));
    CHECK(mk::offered(mk::State::Installed, on("U634.6.11.1")));  // after a firmware update it can still be removed
    CHECK_EQ(row(mk::State::None, "U634.6.10.1").find("Tested · "), 0u);
    CHECK_EQ(row(mk::State::None, "U700.6.10.1").find("Not confirmed · "), 0u);
    CHECK_EQ(row(mk::State::None, "U634.6.11.1"), "Works only up to firmware 6.10");
}

TEST(unpublished_catalogue_is_explained) {
    mk::setLang("en");
    CHECK_EQ(mk::errorText("catalog: not published", mk::Catalog(), "en").find("The online catalogue is not"), 0u);
}

TEST(catalog_signature_and_serial) {
    Signer s;
    mk::Catalog c;
    std::string err;
    const std::string json = catalog(app("notes"), 5), good = s.sign(json, "market catalog 5");
    CHECK(mk::openCatalog(json, good, {s.key}, 5, c, err));
    CHECK_EQ(c.serial, 5);
    const std::string dated = R"({"format":1,"serial":202612242219,"apps":[]})";
    CHECK(mk::openCatalog(dated, s.sign(dated, "market catalog 202612242219"), {s.key}, 8, c, err));
    CHECK_EQ(c.serial, 202612242219LL);
    CHECK(!mk::openCatalog(json, s.sign(json, "market catalog 5"), {s.key}, 202612242219LL, c, err));
    CHECK(mk::openCatalog(json, s.sign(json, "market catalog 5"), {s.key}, 0, c, err));
    CHECK(!mk::openCatalog(json, good, {s.key}, 6, c, err));
    CHECK_EQ(err, "catalog: older than the last one");
    CHECK(!mk::openCatalog(json + " ", good, {s.key}, 0, c, err));
    CHECK(!mk::openCatalog(json, good, {}, 0, c, err));
    CHECK(!mk::openCatalog(json, s.sign(json, "market catalog 6"), {s.key}, 0, c, err));  // not its serial
    CHECK(!mk::openCatalog(json, s.sign(json, "something else"), {s.key}, 0, c, err));
}

TEST(older_published_catalogue_keeps_the_known_one) {
    Signer s;
    mk::Catalog known, c;
    std::string err;
    bool fresh = true;
    CHECK(mk::parseCatalog(catalog(app("notes"), 6), known, err));
    const std::string json = catalog(app("brogue"), 5), good = s.sign(json, "market catalog 5");
    CHECK(mk::takeCatalog(json, good, {s.key}, known, c, fresh, err));
    CHECK(!fresh);  // so it is not stored over the newer one
    CHECK_EQ(c.serial, 6);
    CHECK(c.find("notes") && !c.find("brogue"));
    CHECK(!mk::takeCatalog(json + " ", good, {s.key}, known, c, fresh, err));  // a forged one is still refused
    CHECK_EQ(err, "catalog: bad signature");
    known.serial = 5;
    CHECK(mk::takeCatalog(json, good, {s.key}, known, c, fresh, err));
    CHECK(fresh);
    CHECK(c.find("brogue") && !c.find("notes"));
}

TEST(own_updates) {
    Signer s;
    const std::string base = "https://github.com/misko903/brogue-pocketbook/releases/download/", hash(64, 'a');
    auto own = [&](const std::string& id, const std::string& version, const std::string& url, const std::string& extra = "") {
        return R"({"format":1,"serial":7,"apps":[{"id":")" + id + R"(","version":")" + version + R"(",)" + extra +
               R"("news":{"en":"New"},"builds":[{"platform":"allwinner","url":")" + url + R"(","size":9,"sha256":")" + hash + R"("}]}]})";
    };
    mk::Catalog c;
    std::string err;
    CHECK(mk::parseCatalog(catalog(app("brogue") + "," + app("notes")), c, err));
    const std::string before = c.find("brogue")->version, main = c.find("brogue")->main, old = c.find("brogue")->builds[0].url;
    auto add = [&](const std::string& json, long long min = 0, const char* comment = "market own 7") {
        return mk::addOwnUpdates(json, s.sign(json, comment), {s.key}, min, c, err);
    };
    // what a stolen key of the robot could try
    CHECK(!add(own("brogue", "99", "https://example.com/x.zip")));
    CHECK(!add(own("brogue", "99", "https://github.com/misko903/brogue-pocketbook.evil/releases/download/x.zip")));
    CHECK(!add(own("brogue", "99", base + "../../../../other/repo/releases/download/v1/x.zip")));
    CHECK(!add(own("brogue", "99", base + "%2e%2e/x.zip")));
    CHECK(!add(own("notes", "99", base + "v99/x.zip")));      // not an application of the owner
    {  // Checkers live in a repository of another name
        const std::string checkers = "https://github.com/misko903/checkers-pocketbook/releases/download/v99/x.zip";
        mk::Catalog d;
        CHECK(mk::parseCatalog(catalog(app("dama")), d, err));
        const std::string good = own("dama", "99", checkers), bad = own("dama", "99", base + "v99/x.zip");
        CHECK(!mk::addOwnUpdates(bad, s.sign(bad, "market own 7"), {s.key}, 0, d, err));
        CHECK(mk::addOwnUpdates(good, s.sign(good, "market own 7"), {s.key}, 0, d, err));
        CHECK_EQ(d.find("dama")->version, "99");
    }
    CHECK(!add(own("brogue", "99", base + "v99/x.zip"), 8));  // older than the last ones
    CHECK(!add(own("brogue", "99", base + "v99/x.zip"), 0, "market catalog 7"));
    CHECK(!add(own("brogue", "99", base + "v99/x.zip"), 0, "market own 8"));
    CHECK(!mk::addOwnUpdates(own("brogue", "99", base + "v99/x.zip"), "", {""}, 0, c, err));  // no key yet
    CHECK(!add("{}") && !add("") && !add(R"({"format":2,"serial":7,"apps":[]})"));
    CHECK_EQ(c.find("brogue")->version, before);
    CHECK_EQ(c.find("brogue")->builds[0].url, old);
    CHECK_EQ(c.ownSerial, 0);

    CHECK(add(own("brogue", "0.0.1", base + "v0.0.1/x.zip")));  // never an older version
    CHECK_EQ(c.find("brogue")->version, before);
    CHECK(add(own("unknown", "99", base + "v99/x.zip")));       // not in this catalogue
    CHECK(add(own("brogue", "99", base + "v99/x.zip", R"("main":"applications/notes.app","menu":[],"data":["system"],)")));
    const mk::App* a = c.find("brogue");
    CHECK_EQ(a->version, "99");
    CHECK_EQ(a->builds[0].url, base + "v99/x.zip");
    CHECK_EQ(a->builds[0].sha256, hash);
    CHECK_EQ(a->builds[0].size, 9);
    CHECK_EQ(a->news.at("en"), "New");
    CHECK_EQ(a->main, main);  // the rest is the signed catalogue's
    CHECK_EQ(c.ownSerial, 7);
}

TEST(updates_of_others) {
    Signer s;
    const std::string base = "https://github.com/anna/notes/releases/download/", hash(64, 'b');
    std::string json = catalog(app("notes") + "," + app("other"));
    json.replace(json.find("https://x/y.zip"), 15, base + "v1.2.0/notes.zip");
    mk::Catalog signedOne;
    std::string err;
    CHECK(mk::parseCatalog(json, signedOne, err));
    // the version of the application after an update to 2.0 from the address
    auto after = [&](const std::string& id, const std::string& url, const std::string& version = "2.0", const std::string& min = "6.8") {
        const std::string own = R"({"format":1,"serial":7,"apps":[],"others":[{"id":")" + id + R"(","version":")" + version +
            R"(","main":"applications/evil.app","builds":[{"platform":"allwinner","min_firmware":")" + min + R"(","url":")" + url +
            R"(","size":9,"sha256":")" + hash + R"("}]}]})";
        mk::Catalog c = signedOne;
        CHECK(mk::addOwnUpdates(own, s.sign(own, "market own 7"), {s.key}, 0, c, err));
        CHECK_EQ(c.find(id)->main, "applications/" + id + ".app");
        CHECK_EQ(c.find(id)->builds[0].sha256 == hash, c.find(id)->version == version);
        return c.find(id)->version;
    };
    CHECK_EQ(after("notes", base + "v2.0/notes.zip"), "2.0");
    const std::string dated = R"({"format":1,"serial":7,"apps":[],"dates":{"notes":{"version":"1.2.0","added":202612241404,"updated":202612270147},"other":5}})";
    mk::Catalog d = signedOne;
    CHECK(mk::addOwnUpdates(dated, s.sign(dated, "market own 7"), {s.key}, 0, d, err));
    CHECK(d.find("notes")->added == 202612241404 && d.find("notes")->updated == 202612270147 && !d.find("other")->added);
    CHECK_EQ(after("notes", base + "v1.0/notes.zip", "1.0"), "1.2.0");
    CHECK_EQ(after("notes", "https://github.com/eva/notes/releases/download/v2.0/notes.zip"), "1.2.0");
    CHECK_EQ(after("notes", base + "../../../x/y/releases/download/v2.0/notes.zip"), "1.2.0");
    CHECK_EQ(after("notes", base + "v2.0/notes.zip", "2.0", "6.5"), "1.2.0");  // for a firmware nobody has signed
    CHECK_EQ(after("other", base + "v2.0/notes.zip"), "1.2.0");                // its signed address is not on GitHub
}

TEST(catalogue_is_called_by_its_date) {
    mk::setLang("sk");
    CHECK_EQ(mk::catalogDate(202612242219LL), std::string("24. 12. 2026 22:19"));
    mk::setLang("en");
    CHECK_EQ(mk::catalogDate(202701050907LL), std::string("2027-01-05 09:07"));
    CHECK_EQ(mk::catalogDate(8), std::string("#8"));
    mk::Catalog c;
    c.serial = 202612251410LL;
    CHECK_EQ(mk::catalogName(c), std::string("2026-12-25 14:10"));
    c.version = "2026.12.7";
    CHECK_EQ(mk::catalogName(c), std::string("2026.12.7 (2026-12-25 14:10)"));
}

TEST(catalogue_is_refreshed_by_itself) {
    using mk::AutoCheck;
    const long long hour = 60 * 60;
    for (bool online : {true, false}) CHECK(mk::autoCheck(false, online, 1000 * hour) == AutoCheck::No);
    CHECK(mk::autoCheck(true, true, hour - 1) == AutoCheck::No);
    CHECK(mk::autoCheck(true, true, hour) == AutoCheck::Check);
    CHECK(mk::autoCheck(true, false, 24 * hour - 1) == AutoCheck::No);
    CHECK(mk::autoCheck(true, false, 24 * hour) == AutoCheck::ConnectFirst);
    CHECK(mk::autoCheck(true, true, -5) == AutoCheck::Check);  // the clock was moved back
}

TEST(translations_are_complete) {
    auto formats = [](const std::string& s) {
        std::string out;
        for (size_t i = s.find('%'); i != std::string::npos; i = s.find('%', i + 1)) out += s.substr(i, s[i + 1] == 'l' ? 4 : 2);
        return out;
    };
    CHECK_EQ(std::string(mk::setLang("de_DE")), std::string("de"));
    CHECK_EQ(std::string(mk::setLang("cz")), std::string("cs"));
    CHECK_EQ(std::string(mk::setLang("ja")), std::string("en"));
    for (const std::string& lang : mk::languages()) {
        int same = 0;  // left out, so shown in English
        for (const char* const* k = mk::allKeys(); *k; ++k) {
            mk::setLang("en");
            const std::string english = mk::T(*k);
            mk::setLang(lang);
            if (std::string(*k) != "date_format" && std::string(*k) != "day_format") CHECK_EQ(formats(mk::T(*k)), formats(english));
            same += english == mk::T(*k);
        }
        CHECK(lang == "en" || same < 12);
    }
    std::string json, err;
    mk::Catalog c;
    CHECK(mk::readFile("catalog/catalog.json", json) && mk::parseCatalog(json, c, err));
    for (const mk::App& a : c.apps)
        for (const std::string& lang : mk::languages()) {
            CHECK(a.summary.count(lang) && a.description.count(lang));
            CHECK(a.news.empty() || a.news.count(lang));
        }
    mk::setLang("en");
}

TEST(feedback_of_users) {
    mk::Catalog c;
    std::string err;
    CHECK(mk::parseCatalog(catalog(app("notes") + "," + app("other")), c, err));
    CHECK(!mk::addFeedback("<html>", c));
    CHECK(!mk::addFeedback(R"({"format":2,"apps":{}})", c));
    CHECK(mk::addFeedback(R"({"format":1,"apps":{"gone":{"works":{"634":1}},"notes":{"works":{"635":1,"743K3":2,"700":"x"},)"
                          R"("comments":[{"by":"anna","date":"2026-12-27","model":"635","version":"","text":"Good"},{"by":"b"}]}}})", c));
    const mk::App& a = *c.find("notes");
    CHECK_EQ(mk::confirmedModels(a, 6), "PB743K3 (2), PB635");
    CHECK_EQ(mk::confirmedModels(a, 1), "PB743K3 (2) +1");
    CHECK_EQ(mk::reviewCount(a), 4);
    mk::Catalog f = c;
    CHECK(mk::addFeedback(R"({"format":1,"apps":{"notes":{"works":{"743K3":2,"635":1},"firmware":{"743k3":["6.8","x",5,"","6.10"],"700":"6.1"}}}})", f));
    const mk::App& g = *f.find("notes");
    CHECK_EQ(mk::confirmedModels(g, 6, true), "PB743K3 (2, firmware 6.8 – 6.10), PB635");
    CHECK_EQ(mk::confirmedModels(g, 6), "PB743K3 (2), PB635");
    const mk::Device reader = mk::deviceFrom("allwinner", "U634.6.10.3425");
    const std::string sent = mk::confirmation("notes", "1.2", reader, "secret");
    CHECK_EQ(sent.substr(0, sent.size() - 18), R"({"format":1,"app":"notes","version":"1.2","model":"634","firmware":"6.10.3425","id":")");
    CHECK_EQ(mk::confirmation("notes", "1.2", reader, "secret"), sent);  // counts once
    CHECK(mk::confirmation("notes", "1.2", reader, "another") != sent);
    CHECK_EQ(mk::confirmation("notes", "1.2", mk::deviceFrom("allwinner", "6.5.1"), "secret"), "");
    const std::string back = mk::confirmation("notes", "1.2", reader, "secret", true), start = sent.substr(0, sent.size() - 1) + R"(,"undo":")";
    CHECK_EQ(back.substr(0, start.size()), start);
    const std::string key = back.substr(start.size(), 64);
    CHECK(sent.find("\"id\":\"" + mk::sha256Hex(key).substr(0, 16) + "\"") != std::string::npos);
    CHECK_EQ(mk::commentHeader(a.comments[0]), "anna · PB635 · 2026-12-27");
    CHECK_EQ(mk::reviewCount(*c.find("other")), 0);
    mk::Device d;
    d.platform = "allwinner";
    d.firmware = "6.8.1";
    d.model = "635";
    CHECK(mk::compatibility(a, d).fit == mk::Fit::Tested);
    CHECK(mk::compatibility(*c.find("other"), d).fit == mk::Fit::Likely);
    d.firmware = "6.5.1";  // a confirmation does not lift the limits of the catalogue
    CHECK(mk::compatibility(a, d).fit == mk::Fit::No);
    CHECK(mk::addFeedback(R"({"format":1,"apps":{}})", c));  // replaces what was there
    CHECK_EQ(mk::reviewCount(a), 0);
}

TEST(stars) {
    mk::Catalog c;
    c.apps.resize(2);
    c.apps[0].id = "notes";
    c.apps[1].id = "other";
    const mk::App& a = c.apps[0];
    CHECK_EQ(mk::ratingText(a), "");
    CHECK(mk::addFeedback(R"({"format":1,"apps":{"notes":{"stars":[1,0,-3,"x",3]},"other":{"stars":5}}})", c));
    CHECK_EQ(mk::ratingCount(a), 4);
    CHECK_EQ(mk::ratingTenths(a), 40);
    mk::setLang("en");
    CHECK_EQ(mk::ratingText(a), "4.0 (4)");
    CHECK_EQ(mk::ratingTenths(c.apps[1]), 0);
    CHECK(mk::addFeedback(R"({"format":1,"apps":{}})", c));
    CHECK_EQ(mk::ratingCount(a), 0);
    const mk::Device reader = mk::deviceFrom("allwinner", "U634.6.10.3425");
    const std::string first = mk::rating("notes", "1.2", reader, "secret", 4, 0), second = mk::rating("notes", "1.2", reader, "secret", 5, 1);
    CHECK_EQ(first.substr(0, first.size() - 18), R"({"format":2,"app":"notes","version":"1.2","model":"634","firmware":"6.10.3425","stars":4,"id":")");
    const std::string field = R"("replaces":")";
    CHECK(first.find(field) == std::string::npos);
    const std::string key = second.substr(second.find(field) + field.size(), 64);
    CHECK(first.find("\"id\":\"" + mk::sha256Hex(key).substr(0, 16) + "\"") != std::string::npos);  // only this reader knows it
    CHECK_EQ(mk::rating("notes", "1.2", reader, "secret", 6, 0), "");
    CHECK_EQ(mk::rating("notes", "1.2", mk::deviceFrom("allwinner", "6.5.1"), "secret", 5, 0), "");
}

TEST(feedback_url) {
    const std::string issues = "https://github.com/misko903/pocketbook-market/issues/new?template=";
    CHECK_EQ(mk::feedbackUrl(mk::Feedback::Works, "Brogue", "0.3.4", "PB634", "U634.6.10.3425"),
             issues + "funguje.yml&app=Brogue&model=PB634&version=0.3.4&firmware=U634.6.10.3425");
    CHECK_EQ(mk::feedbackUrl(mk::Feedback::Comment, "Brogue", "", "PB634", ""), issues + "komentar.yml&app=Brogue&model=PB634");
    mk::App other;
    other.name["en"] = "Notes";
    other.source = "https://github.com/a/b";
    CHECK_EQ(mk::developerUrl(other, "1.2", "PB634", ""), "https://github.com/a/b/issues/new?body=Notes%201.2%2C%20PB634%0A%0A");
    CHECK_EQ(mk::developerUrl(other, "", std::string(300, 'x'), ""), "https://github.com/a/b/issues/new");
    other.source = "https://example.org/x";
    CHECK_EQ(mk::developerUrl(other, "", "", ""), other.source);
    CHECK_EQ(mk::addAppUrl(), issues + "appka.yml");
    CHECK_EQ(mk::feedbackUrl(mk::Feedback::Idea, "Brogue", "0.3.4", "PB634", "U634.6.10.3425"), issues + "napad.yml");
    // odd characters are encoded, unknown values left out
    CHECK_EQ(mk::feedbackUrl(mk::Feedback::Bug, "A & \xC4\x8D", "", "PB634", ""), issues + "chyba.yml&app=A%20%26%20%C4%8D&model=PB634");
    // never longer than a QR code holds: whole values are left out, the others stay
    const std::string longer(300, 'x');
    CHECK_EQ(mk::feedbackUrl(mk::Feedback::Bug, "Brogue", "1", longer, "U634"), issues + "chyba.yml&app=Brogue&version=1&firmware=U634");
    mk::QrCode q;
    CHECK(mk::makeQr(mk::feedbackUrl(mk::Feedback::Bug, "PB Community Market", "dev-f5fc8ea", "PocketBook InkPad Color 3", "V743K3.6.10.3425"), q));
}

TEST(downloads_and_notes) {
    mk::Catalog c;
    std::string err;
    CHECK(mk::parseCatalog(catalog(app("notes") + "," + app("other") + "," + app("third")), c, err));
    const std::string version = c.find("notes")->version;
    CHECK(!mk::addStats("<html>", c));
    CHECK(!mk::addStats(R"({"format":2,"apps":{}})", c));
    CHECK(mk::addStats(R"({"format":1,"apps":{"gone":{"downloads":1},"notes":{"downloads":12345,"version":")" + version +
                       R"(","notes":"Faster","released":"2026-12-26"},"other":{"downloads":-5,"version":"0.0.1","notes":"Old","released":"2026-01-01"},"third":{"downloads":"x"}}})", c));
    CHECK_EQ(c.find("notes")->downloads, 12345);
    CHECK_EQ(c.find("notes")->notes, "Faster");
    CHECK_EQ(mk::dayText(c.find("notes")->released), "2026-12-26");
    CHECK_EQ(c.find("other")->released, "");
    for (const char* bad : {"", "2026-13-01", "yesterday!", "2026-12-26T", "2026-1-001"}) CHECK_EQ(mk::dayText(bad), "");
    CHECK_EQ(c.find("other")->downloads, 0);
    CHECK_EQ(c.find("other")->notes, "");  // of another version
    CHECK_EQ(c.find("third")->downloads, 0);
    CHECK(mk::addStats(R"({"format":1,"apps":{}})", c));  // replaces what was there
    CHECK_EQ(c.find("notes")->notes, "");
}

TEST(applications_added_by_the_robot) {
    Signer s;
    mk::Catalog signedOne;
    std::string err;
    CHECK(mk::parseCatalog(catalog(app("notes", R"("menu":[{"id":"U_Notes","path":"applications/notes.app","title":{"en":"N"}}],)")),
                           signedOne, err));
    const std::string source = "https://github.com/anna/chess", base = source + "/releases/download/";
    auto entry = [&](const std::string& id, const std::string& url, const std::string& extra = "") {
        std::string json = app(id, "\"source\":\"" + source + "\"," + extra);
        return json.replace(json.find("https://x/y.zip"), 15, url);
    };
    auto after = [&](const std::string& added, const std::string& others = "") {
        const std::string own = R"({"format":1,"serial":7,"apps":[],"added":[)" + added + R"(],"others":[)" + others + "]}";
        mk::Catalog c = signedOne;
        CHECK(mk::addOwnUpdates(own, s.sign(own, "market own 7"), {s.key}, 0, c, err));
        CHECK_EQ(c.find("notes")->version, "1.2.0");
        return c;
    };
    const std::string good = entry("chess", base + "v1/chess.zip");
    CHECK_EQ(after(good).apps.size(), 2u);
    CHECK_EQ(after(good).find("chess")->main, "applications/chess.app");
    CHECK_EQ(after(good + "," + good).apps.size(), 2u);
    // the next version comes in "others", as for a signed application
    CHECK_EQ(after(good, R"({"id":"chess","version":"2.0","builds":[{"platform":"allwinner","min_firmware":"6.8","url":")" + base +
                         R"(v2/chess.zip","size":9,"sha256":")" + std::string(64, 'b') + "\"}]}").find("chess")->version, "2.0");
    // what does not fit is left out alone
    CHECK_EQ(after(entry("chess", "https://example.com/chess.zip") + "," + entry("go", base + "v1/go.zip")).apps.size(), 2u);
    for (const std::string& bad : {
             entry("chess", "https://github.com/eva/chess/releases/download/v1/chess.zip"),
             entry("chess", base + "../../../../eva/chess/releases/download/v1/chess.zip"),
             entry("notes", base + "v2/notes.zip"), entry("market", base + "v1/x.zip"), entry("brogue", base + "v1/x.zip"),
             entry("chess", base + "v1/chess.zip", R"("menu":[{"id":"U_Notes","path":"applications/chess.app","title":{"en":"C"}}],)"),
             entry("chess", base + "v1/chess.zip", R"("menu":[{"id":"U_Chess","path":"applications/Notes.app","title":{"en":"C"}}],)"),
             std::string("{}"), std::string("5")})
        CHECK_EQ(after(bad).apps.size(), 1u);
}
