#include "app.h"

#include <dlfcn.h>
#include <inkview.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>

#include "appicon.h"
#include "brand.h"
#include "desktop.h"
#include "embedded.h"
#include "fsutil.h"
#include "http.h"
#include "i18n.h"
#include "oldfiles.h"
#include "sha256.h"
#include "signature.h"
#include "util.h"

namespace mk {

namespace {

#ifndef MK_STORAGE  // the simulator on a PC uses another folder
#define MK_STORAGE "/mnt/ext1"
#endif
#ifndef MK_CARD
#define MK_CARD "/mnt/ext2"
#endif
const std::string ROOT = MK_STORAGE;
const std::string PROGRAM_DIR = ROOT + "/applications/" + MARKET_ID;
const std::string CONFIG = PROGRAM_DIR + "/data";  // no .txt in here: the reader would show it among the books
const std::string WAITING = CONFIG + "/restart";  // the boot and the applications installed since then
const char* const BOOT_ID = "/proc/sys/kernel/random/boot_id";
const std::string LOG_PATH = CONFIG + "/market.log";
const std::string CATALOG_PATH = CONFIG + "/catalog.json";
const std::string UPDATED_PATH = CONFIG + "/updated";  // the version the market has just been updated to
const std::string OWN_PATH = CONFIG + "/own.json";
const std::string FEEDBACK_PATH = CONFIG + "/feedback.json";
const std::string STATS_PATH = CONFIG + "/stats.json";
const std::string CHECKED_PATH = CONFIG + "/checked";  // time of the last quiet check
const std::string AUTO_PATH = CONFIG + "/auto_refresh";  // "0": the catalogue is refreshed only by hand
const std::string DARK_PATH = CONFIG + "/dark";         // "1": dark mode, on firmware without its own
const std::string ASKED_PATH = CONFIG + "/asked";      // see askAbout in view.h
const std::string SECRET_PATH = CONFIG + "/secret";      // see confirmation in view.h
const std::string WORKS_PATH = CONFIG + "/works";      // the applications confirmed here, each with the model
const std::string RATED_PATH = CONFIG + "/stars";      // the stars given here: application, round (rating in view.h), stars
const std::string SEEN_PATH = CONFIG + "/news_seen";   // the newest time in the list of news when it was last open
const std::string GROUPS_PATH = CONFIG + "/menu_groups.json";  // the own groups of the user, see desktop.h
const std::string OFFERED_PATH = CONFIG + "/list_offered";  // the installation of the list was offered at the start
const char* const APP_LIST = "/PB Community Market apps.list";  // in the root, for USB; a .txt would be among the books
const std::string SHOTS = CONFIG + "/shots";           // screenshots seen so far, named by their SHA-256
const long MAX_LOG = 256 * 1024;
const char* const CATEGORIES[] = {"library", "reading", "audio", "tools", "games", "system"};

// Pages with games made for electronic ink, opened in the browser of the reader.
const struct {
    const char *name, *url, *text;
} WEB_GAMES[] = {
    {"PaperGames", "https://yourchaoschris.github.io/PaperGames/", "web_papergames"},
    {"Games for e-ink", "https://games.e-ink.me/en/", "web_eink_games"},
    {"ReKindle", "https://rekindle.ink/", "web_rekindle"},
    {"e-ink CLUB", "https://e-ink.club/", "web_eink_club"},
};

Icon categoryIcon(const std::string& category) {
    return category == "library"   ? Icon::Library
           : category == "reading" ? Icon::Reading
           : category == "audio"   ? Icon::Audio
           : category == "games"   ? Icon::Games
                                   : Icon::Tools;
}


const std::vector<std::string> KEYS = {
#include "trusted_keys.inc"
};
const std::vector<std::string> ROBOT_KEYS = {
#include "robot_key.inc"
};

Ui* ui = nullptr;
ifont *titleFont = nullptr, *rowFont = nullptr, *subFont = nullptr, *subBoldFont = nullptr;
std::function<void()> laterFn;
std::function<void(int)> dialogDone;
char typed[256];  // of the keyboard
std::function<void(const std::string&)> typedDone;

void laterTrampoline() {
    auto fn = std::move(laterFn);
    laterFn = nullptr;
    if (fn) fn();
}
// Runs fn from the event loop a moment later (outside dialog callbacks).
void later(std::function<void()> fn) {
    laterFn = std::move(fn);
    SetHardTimer("mk_later", laterTrampoline, 150);
}
void taskTimer() { ui->pollTask(); }
void quietTrampoline() { ui->pollQuiet(); }
void progressTrampoline(int) { ui->cancelTask(); }
void dialogTrampoline(int button) {
    auto fn = std::move(dialogDone);
    dialogDone = nullptr;
    if (fn) later([fn, button] { fn(button); });
}

void typedTrampoline(char* text) {  // nullptr: cancelled
    auto fn = std::move(typedDone);
    typedDone = nullptr;
    const std::string words = text ? trim(text) : "";
    if (fn) later([fn, words] { fn(words); });
}

void dialog(int icon, const std::string& text, const char* b1, const char* b2, const char* b3,
            std::function<void(int)> done) {
    dialogDone = std::move(done);
    if (b3) Dialog3(icon, T("title"), text.c_str(), b1, b2, b3, dialogTrampoline);
    else Dialog(icon, T("title"), text.c_str(), b1, b2, dialogTrampoline);
}
void info(int icon, const std::string& text) { dialog(icon, text, T("close"), nullptr, nullptr, [](int) {}); }

// The stars given on this reader; round -1: none so far.
struct Rated {
    int round = -1, stars = 0;
};
std::map<std::string, Rated> ratedHere() {
    std::map<std::string, Rated> out;
    std::string saved;
    readFile(RATED_PATH, saved);
    std::istringstream lines(saved);
    Rated r;
    for (std::string id; lines >> id >> r.round >> r.stars;)
        if (r.round >= 0 && r.stars >= 0 && r.stars <= 5) out[id] = r;
    return out;
}

const int CIRCLE = 0xbbbbbb;  // behind the icon of a button

// A filled frame with round corners. DrawRectRound of the firmware breaks the line at the bottom.
void fillRound(int x, int y, int w, int h, int r, int line, int frame, int inside) {
    FillArea(x + r, y, w - 2 * r, h, frame);
    FillArea(x, y + r, w, h - 2 * r, frame);
    FillArea(x + r, y + line, w - 2 * r, h - 2 * line, inside);
    FillArea(x + line, y + r, w - 2 * line, h - 2 * r, inside);
    auto part = [](double d) { return std::max(0.0, std::min(1.0, d + 0.5)); };  // of the pixel inside the circle
    for (int i = 0; i < r; ++i)
        for (int j = 0; j < r; ++j) {
            const double dx = r - i - 0.5, dy = r - j - 0.5;
            const double d = std::sqrt(dx * dx + dy * dy), outer = part(r - d), inner = part(r - line - d);
            const int gray = static_cast<int>((paper() & 0xff) * (1 - outer) + (frame & 0xff) * (outer - inner) + (inside & 0xff) * inner);
            for (const int px : {x + i, x + w - 1 - i})
                for (const int py : {y + j, y + h - 1 - j}) FillArea(px, py, 1, 1, gray * 0x010101);
        }
}

std::string orUnknown(const char* s) { return s && *s ? s : "?"; }

long long freeSpace() {
    struct statvfs s;
    return statvfs(ROOT.c_str(), &s) == 0 ? static_cast<long long>(s.f_bavail) * static_cast<long long>(s.f_frsize) : -1;
}

}  // namespace

void appLog(const char* fmt, ...) {
    static std::mutex mutex;
    static FILE* f = nullptr;
    std::lock_guard<std::mutex> lock(mutex);
    if (!f) {
        makeDirs(CONFIG);
        struct stat st;
        bool big = stat(LOG_PATH.c_str(), &st) == 0 && st.st_size > MAX_LOG;
        f = std::fopen(LOG_PATH.c_str(), big ? "w" : "a");
        if (!f) return;
    }
    std::time_t t = std::time(nullptr);
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    std::fprintf(f, "[%s] ", stamp);
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(f, fmt, ap);
    va_end(ap);
    std::fputc('\n', f);
    std::fflush(f);
}

void renameOldFiles() { moveOldFiles(PROGRAM_DIR); }

Ui::Ui() : installer_(ROOT) {
    ui = this;
    Http::globalInit();
}

int Ui::onEvent(int type, int par1, int par2) {
    switch (type) {
        case EVT_INIT: {
            const std::string code = toLower(orUnknown(currentLang()).substr(0, 2));
            lang_ = setLang(code);
            device_ = deviceFrom(MK_PLATFORM, orUnknown(GetSoftwareVersion()));
            SetPanelType(PANEL_ENABLED);
            appLog("start %s, lang %s, reader %s, firmware %s -> model %s, %s", MK_VERSION, code.c_str(),
                   orUnknown(GetDeviceModel()).c_str(), orUnknown(GetSoftwareVersion()).c_str(), device_.model.c_str(),
                   device_.firmware.c_str());
            std::string dark;
            followsReader_ = followDarkMode();
            setDark(!followsReader_ && readFile(DARK_PATH, dark) && dark == "1");
            installer_.load();
            installer_.hidePapers();
            loadWaiting();
            loadCatalog();
            break;
        }
        case EVT_SHOW:
            if (!task_) installer_.lookAgain();
            draw();
            if (!started_) {
                started_ = true;
                std::string view, saved;
                if (readFile(GROUPS_PATH, saved)) own_ = parseOwnGroups(saved);
                std::vector<std::string> ids = {std::string("U_") + MARKET_ID};
                for (const auto& r : installer_.installed()) ids.insert(ids.end(), r.second.menu.begin(), r.second.menu.end());
                const bool reset = ids.size() > 1 && readFile(ROOT + "/" + VIEW_JSON, view) && menuWasReset(view, ids);
                if (reset) appLog("menu: the original one is back");
                groupsPaused_ = reset;
                prepareFiles();
                const bool moved = refreshMenu(reset) || reset;
                std::string version;
                const bool updated = readFile(UPDATED_PATH, version);
                if (updated) {
                    removeFile(UPDATED_PATH);
                    // the new version may show data that the old one did not download
                    if (QueryNetwork() & NET_CONNECTED) removeFile(CHECKED_PATH);
                }
                groupsPaused_ = reset && askRestoreGroups();
                if (groupsPaused_) {  // the question is shown
                } else if (updated && version == MK_VERSION) info(ICON_INFORMATION, Tf("market_updated", MK_VERSION));
                else if (moved) info(ICON_INFORMATION, T("menu_changed"));
                checkQuietly();
                if (!updated && !moved) offerApps() || askWorks();
            }
            break;
        case EVT_INVERTED:  // dark mode switched in the panel; the rest is inverted by the firmware
            if (screen_ == Screen::Shots || screen_ == Screen::Address) draw();
            else FullUpdate();
            break;
        case EVT_POINTERUP:
            typing_ = false;  // the keyboard takes the taps while it is there
            tap(par1, par2);
            break;
        case EVT_KEYPRESS:
            typing_ = false;
            if (task_) {
                if (par1 == IV_KEY_BACK) cancelTask();
            } else {
                key(par1);
            }
            break;
        case EVT_EXIT:
            appLog("exit");
            if (task_) {  // an installation is finished, a download stops
                task_->cancel = true;
                if (thread_.joinable()) thread_.join();
            }
            if (quiet_) quiet_->cancel = true;
            if (quietThread_.joinable()) quietThread_.join();
            break;
        default:
            break;
    }
    return 0;
}

// --- catalogue ------------------------------------------------------------------------------

void Ui::loadCatalog() {
    std::string err, json, sig;
    if (!parseCatalog(builtInCatalog(), catalog_, err)) appLog("built-in catalogue: %s", err.c_str());
    if (readFile(CATALOG_PATH, json) && readFile(CATALOG_PATH + ".minisig", sig)) {
        Catalog stored;
        if (openCatalog(json, sig, KEYS, catalog_.serial, stored, err)) catalog_ = stored;
        else appLog("stored catalogue: %s", err.c_str());
    }
    addOwn(catalog_);
    if (readFile(FEEDBACK_PATH, json)) addFeedback(json, catalog_);
    addOwnConfirmations(catalog_);
    if (readFile(STATS_PATH, json)) addStats(json, catalog_);
    appLog("catalogue %lld, %d apps", catalog_.serial, static_cast<int>(catalog_.apps.size()));
}

void Ui::addOwn(Catalog& catalog) {
    std::string json, sig, err;
    if (!readFile(OWN_PATH, json) || !readFile(OWN_PATH + ".minisig", sig)) return;
    if (!addOwnUpdates(json, sig, ROBOT_KEYS, 0, catalog, err)) appLog("%s", err.c_str());
}

bool Ui::fetchCatalog(const std::atomic<bool>* cancel, long long current, Catalog& out, std::string& err) {
    Http http;
    http.setCancel(cancel);
    std::string json, sig;
    auto get = [&](const std::string& url, std::string& body) {
        HttpResponse r;
        if (!http.request("GET", url, {}, "", 60, r, err)) return false;
        body = r.body;
        if (r.code != 200) err = r.code == 404 ? "catalog: not published" : "HTTP " + std::to_string(r.code);
        return r.code == 200;
    };
    // the signature last: a pair torn by a power cut is refused at the next start and the built-in one is used
    auto store = [&](const std::string& path) {
        return writeFileAtomic(path, json) && writeFileAtomic(path + ".minisig", sig);
    };
    if (!get(std::string(CATALOG_URL) + ".minisig", sig) || !get(CATALOG_URL, json)) return false;
    if (!openCatalog(json, sig, KEYS, current, out, err)) return false;
    if (!store(CATALOG_PATH)) {
        err = "write: catalog.json";
        return false;
    }
    // the catalogue is good without them, too
    Catalog stored = out, fresh = out;
    addOwn(stored);
    if (get(std::string(OWN_URL) + ".minisig", sig) && get(OWN_URL, json) &&
        addOwnUpdates(json, sig, ROBOT_KEYS, stored.ownSerial, fresh, err) && store(OWN_PATH)) {
        out = fresh;
    } else {
        appLog("own updates not taken: %s", err.c_str());
        out = stored;
    }
    if (get(FEEDBACK_URL, json) && addFeedback(json, out)) writeFileAtomic(FEEDBACK_PATH, json);
    else if (readFile(FEEDBACK_PATH, json)) addFeedback(json, out);
    addOwnConfirmations(out);
    if (get(STATS_URL, json) && addStats(json, out)) writeFileAtomic(STATS_PATH, json);
    else if (readFile(STATS_PATH, json)) addStats(json, out);
    err.clear();
    return true;
}

void Ui::refreshCatalog() {
    if (quiet_) {  // both would write the same files
        quiet_->cancel = true;
        quietThread_.join();
        quiet_.reset();
    }
    if (!online()) return;
    auto fresh = std::make_shared<Catalog>();
    const long long current = catalog_.serial;
    run(T("refreshing"), [fresh, current](Task& t, std::string& err) {
        return fetchCatalog(&t.cancel, current, *fresh, err);
    }, [this, fresh](bool ok, const std::string& err) {
        if (ok) {
            catalog_ = *fresh;
            refreshMenu();
        }
        if (!ok || filtered(Filter::Updates, "").empty()) {
            draw();
            return ok ? info(ICON_INFORMATION, T("refreshed")) : error(err);
        }
        filter_ = Filter::Updates;
        category_.clear();
        open(Screen::List);
    });
}

bool Ui::autoRefresh() const {
    std::string text;
    return !readFile(AUTO_PATH, text) || text != "0";
}

void Ui::setAutoRefresh(bool on) {
    const bool written = writeFileAtomic(AUTO_PATH, on ? "1" : "0");
    draw();
    if (!written) error("write: auto_refresh");
}

void Ui::setDarkMode(bool on) {
    const bool written = writeFileAtomic(DARK_PATH, on ? "1" : "0");
    setDark(on);
    draw();
    if (!written) error("write: dark");
}

void Ui::checkQuietly() {
    std::string last;
    const long long now = std::time(nullptr);
    if (!readFile(CHECKED_PATH, last)) last = "0";
    const AutoCheck check = autoCheck(autoRefresh(), (QueryNetwork() & NET_CONNECTED) != 0, now - std::atoll(last.c_str()));
    if (check == AutoCheck::No) return;
    writeFileAtomic(CHECKED_PATH, std::to_string(now));
    if (check == AutoCheck::ConnectFirst) {
        // without a message when there is no Wi-Fi; looked up at run time, older firmware may lack it
        auto connect = reinterpret_cast<int (*)(const char*)>(dlsym(RTLD_DEFAULT, "NetConnectSilent"));
        if (!connect) return;
        drawConnecting();
        const int rc = connect(nullptr);
        appLog("NetConnectSilent rc=%d", rc);
        draw();
        if (rc != NET_OK) return;
    }
    quiet_.reset(new Quiet());
    Quiet* q = quiet_.get();
    const long long current = catalog_.serial;
    quietThread_ = std::thread([q, current] {
        q->ok = fetchCatalog(&q->cancel, current, q->catalog, q->err);
        q->done = true;
    });
    SetHardTimer("mk_quiet", quietTrampoline, 1000);
}

// The new catalogue comes in only while the main menu is shown and nothing else is going on.
void Ui::pollQuiet() {
    if (!quiet_) return;
    if (!quiet_->done.load() || task_ || dialogDone || laterFn || typing_ || screen_ != Screen::Main) {
        SetHardTimer("mk_quiet", quietTrampoline, 1000);
        return;
    }
    quietThread_.join();
    appLog("quiet check: %s", quiet_->ok ? "ok" : quiet_->err.c_str());
    const bool newer = quiet_->ok && (quiet_->catalog.serial > catalog_.serial || quiet_->catalog.ownSerial > catalog_.ownSerial ||
                                      quiet_->catalog.feedback != catalog_.feedback || quiet_->catalog.stats != catalog_.stats);
    if (newer) catalog_ = quiet_->catalog;
    quiet_.reset();
    if (!newer) return;
    const bool moved = refreshMenu();
    draw();
    if (moved) info(ICON_INFORMATION, T("menu_changed"));
}

State Ui::stateOf(const App& a) const {
    if (a.id != MARKET_ID) return installer_.state(a);
    return compareVersions(MK_VERSION, a.version) < 0 ? State::Update : State::Installed;
}

std::vector<const App*> Ui::filtered(Filter f, const std::string& category) const {
    std::vector<const App*> out;
    std::map<const App*, long long> order;  // before the name
    for (const App& a : catalog_.apps) {
        const Compatibility c = compatibility(a, device_);
        // the state reads the whole program from the storage: only where it matters
        const bool matters = f == Filter::Updates || f == Filter::Installed || c.fit == Fit::No;
        const int rank = f == Filter::Search ? searchRank(a, category, lang_) : 0;
        if (rank < 0) continue;
        const State s = matters ? stateOf(a) : State::None;
        const bool fits = offered(s, c);
        if ((f == Filter::All && fits) || (f == Filter::Category && fits && a.category == category) ||
            (f == Filter::Unsuitable && !fits) || (f == Filter::Updates && s == State::Update && c.build) ||
            (f == Filter::Installed && s != State::None) || (f == Filter::News && fits && a.added) ||
            (f == Filter::Popular && fits && a.downloads && a.id != MARKET_ID) || f == Filter::Search)
            out.push_back(&a);
        // the newest first; what was searched for by name before the others, and what does not run here last
        order[&a] = f == Filter::News ? -std::max(a.added, a.updated) : f == Filter::Popular ? -a.downloads : f == Filter::Search ? rank + (fits ? 0 : 2) : 0;
    }
    std::stable_sort(out.begin(), out.end(), [this, &order](const App* a, const App* b) {
        if (order[a] != order[b]) return order[a] < order[b];
        return toLower(pick(a->name, lang_)) < toLower(pick(b->name, lang_));
    });
    const size_t NEWS = 20;
    if (f == Filter::News && out.size() > NEWS) out.resize(NEWS);
    return out;
}

// --- screens --------------------------------------------------------------------------------

void Ui::open(Screen s) {
    screen_ = s;
    pager_.reset();
    focus_ = keys_ ? 0 : -1;
    draw();
}

void Ui::back() {
    if (screen_ == Screen::Main) {
        CloseApp();
    } else if (screen_ == Screen::Shots) {
        open(Screen::Detail);
    } else if (screen_ == Screen::Detail) {
        startPage_ = listPage_;
        showId_ = appId_;
        open(Screen::List);
    } else if (screen_ == Screen::Address) {
        open(addressFrom_);
    } else if (screen_ == Screen::Web) {
        open(Screen::List);
    } else if (screen_ == Screen::List && filter_ == Filter::Popular) {
        filter_ = Filter::All;
        open(Screen::List);
    } else if (screen_ == Screen::Comments) {
        open(Screen::Feedback);
    } else if (screen_ == Screen::Rate) {
        open(rateFrom_);
    } else if (screen_ == Screen::Group) {
        open(Screen::Groups);
    } else if (screen_ == Screen::Groups) {
        open(Screen::Settings);
        if (groupsChanged_) info(ICON_INFORMATION, T("menu_changed"));
        groupsChanged_ = false;
    } else if (screen_ == Screen::Settings || screen_ == Screen::About ||
               (screen_ == Screen::List && filter_ == Filter::Unsuitable)) {
        open(Screen::More);
    } else if (screen_ == Screen::Feedback) {
        open(feedbackFrom_);
    } else {
        open(Screen::Main);
    }
}

int Ui::unseenNews(const std::vector<const App*>& news) const {
    std::string text;
    if (readFile(SEEN_PATH, text)) return newsCount(news, std::atoll(text.c_str()));
    newsSeen(news);  // the first start: everything would be new
    return 0;
}

void Ui::newsSeen(const std::vector<const App*>& news) const {
    if (news.empty()) return;
    const std::string now = std::to_string(std::max(news[0]->added, news[0]->updated));  // the newest is the first
    std::string text;
    if (readFile(SEEN_PATH, text) && text == now) return;
    makeDirs(CONFIG);
    if (!writeFileAtomic(SEEN_PATH, now)) appLog("write: news_seen");
}

void Ui::buildRows() {
    rows_.clear();
    auto list = [this](Filter f, const std::string& category) {
        return [this, f, category] {
            filter_ = f;
            category_ = category;
            open(Screen::List);
        };
    };
    auto add = [&](const std::string& title, Icon icon, Filter f, const std::string& category, bool always) {
        const int n = static_cast<int>(filtered(f, category).size());
        if (n || always) rows_.push_back({title, "", icon, list(f, category), "", -1, "", n});
    };
    if (screen_ == Screen::Main) {
        add(T("updates"), Icon::Update, Filter::Updates, "", false);
        const std::vector<const App*> news = filtered(Filter::News, "");
        const int unseen = unseenNews(news);
        if (!news.empty()) rows_.push_back({T("whats_new"), "", Icon::New, list(Filter::News, ""), "", -1, "", unseen ? unseen : -1, true});
        add(T("all_apps"), Icon::Apps, Filter::All, "", true);
        for (const char* c : CATEGORIES)
            if (std::string(c) != "system") add(categoryName(c), categoryIcon(c), Filter::Category, c, false);
        add(T("installed_apps"), Icon::Check, Filter::Installed, "", true);
    } else if (screen_ == Screen::More) {
        rows_.push_back({T("add_app"), T("add_app_sub"), Icon::Plus, [this] { showAddress(T("add_app_text"), addAppUrl()); }, ""});
        rows_.push_back({T("settings"), T("settings_sub"), Icon::Gear, [this] { open(Screen::Settings); }, ""});
        const int n = static_cast<int>(filtered(Filter::Unsuitable, "").size());
        if (n) rows_.push_back({T("unsuitable"), Tf("count", n), Icon::Folder, list(Filter::Unsuitable, ""), ""});
        rows_.push_back({T("about"), T("about_sub"), Icon::Info, [this] { open(Screen::About); }, ""});
    } else if (screen_ == Screen::Web) {
        for (const auto& g : WEB_GAMES)
            rows_.push_back({g.name, T(g.text), Icon::Web, [this, g] { openWeb(g.url); }, ""});
    } else if (screen_ == Screen::Settings) {
        rows_.push_back({T("check_updates"), Tf("refresh_sub", catalogName(catalog_).c_str()), Icon::Download, [this] { refreshCatalog(); }, ""});
        const bool on = autoRefresh();
        rows_.push_back({T("auto_refresh"), T("auto_refresh_sub"), Icon::Update, [this, on] { setAutoRefresh(!on); }, "", on});
        if (!followsReader_)
            rows_.push_back({T("dark_mode"), T("dark_mode_sub"), Icon::Moon, [this] { setDarkMode(!isDark()); }, "", isDark()});
        rows_.push_back({T("menu_groups"), T("menu_groups_sub"), Icon::Folder, [this] { open(Screen::Groups); }, ""});
        rows_.push_back({T("save_apps"), T("save_apps_sub"), Icon::Save, [this] { saveApps(); }, ""});
        const int missing = static_cast<int>(missingApps().size());
        rows_.push_back({T("install_apps"), T(missing ? "install_apps_sub" : "install_apps_none"), Icon::Download,
                         missing ? std::function<void()>([this] { askInstallApps(); }) : nullptr, "", -1, "", missing ? missing : -1});
    } else if (screen_ == Screen::Groups || screen_ == Screen::Group) {
        buildGroupRows();
    } else if (screen_ == Screen::Feedback) {
        auto form = [this](const char* title, Icon icon, Feedback kind, const char* text) {
            rows_.push_back({T(title), T("feedback_tap"), icon, [this, kind, text] { showForm(kind, text); }, ""});
        };
        const App* about = catalog_.find(feedbackId_);
        const bool market = feedbackId_ == MARKET_ID;
        const int count = about ? reviewCount(*about) : 0;
        if (about && !about->confirmed.empty())
            rows_.push_back({T("confirmed_on"), confirmedModels(*about, 4, true), Icon::Check, nullptr, "", -1, "",
                             count - static_cast<int>(about->comments.size())});
        const bool here = market || (about && stateOf(*about) != State::None);
        if (about) {  // the average and the way to rate in one row
            const std::string average = ratingText(*about);
            Row r = {average.empty() ? T("not_rated") : T("rating") + std::string(": ") + average, "", Icon::Star, nullptr, ""};
            r.stars = (ratingTenths(*about) + 5) / 10;
            if (here && !device_.model.empty()) {
                const int mine = ratedHere()[feedbackId_].stars;
                r.subtitle = mine ? T("rate_mine") + std::string(": ") + std::to_string(mine) : T("rate");
                r.action = [this] { openRate(feedbackId_); };
            }
            rows_.push_back(r);
        }
        if (!count) rows_.push_back({T("no_reviews"), "", Icon::Reviews, nullptr, ""});
        if (about && !about->comments.empty())
            rows_.push_back({T("comments"), "", Icon::Info, [this] {
                commentPage_ = 0;
                open(Screen::Comments);
            }, "", -1, "", static_cast<int>(about->comments.size())});
        if (confirmedHere(feedbackId_)) rows_.push_back({T("works_here"), T("works_done"), Icon::Check, [this] { askUndoConfirm(feedbackId_); }, ""});
        else if (here)
            rows_.push_back({T("works_here"), T("works_tap"), Icon::Check, [this] { askConfirm(feedbackId_); }, ""});
        form("write_comment", Icon::Plus, Feedback::Comment, "comment_text");
        form("report_bug", Icon::Info, Feedback::Bug, "bug_text");
        if (about && !market)
            rows_.push_back({T("write_developer"), about->author, Icon::Mail, [this] {
                const App* a = catalog_.find(feedbackId_);
                const char* model = GetDeviceModel();
                const char* firmware = GetSoftwareVersion();
                if (a) showAddress(T("developer_text"), developerUrl(*a, installer_.version(*a), model ? model : "", firmware ? firmware : ""));
            }, ""});
        if (market) form("suggest_idea", Icon::Plus, Feedback::Idea, "idea_text");
    } else if (screen_ == Screen::Rate) {
        const int mine = ratedHere()[feedbackId_].stars;
        const char* const WORDS[] = {"rate_1", "rate_2", "rate_3", "rate_4", "rate_5"};
        for (int stars = 5; stars > 0; --stars) {
            Row r = {T(WORDS[stars - 1]), stars == mine ? T("rate_mine") : "", stars == mine ? Icon::Check : Icon::None,
                     [this, stars] { askRate(feedbackId_, stars); }, ""};
            r.stars = stars;
            rows_.push_back(r);
        }
        if (mine) rows_.push_back({T("rate_undo"), "", Icon::Undo, [this] { askRate(feedbackId_, 0); }, ""});
    } else if (screen_ == Screen::List) {
        const std::vector<const App*> apps = filtered(filter_, category_);
        if (filter_ == Filter::News) newsSeen(apps);
        if (filter_ == Filter::Updates && apps.size() > 1) {
            std::vector<std::string> ids;
            for (const App* a : apps)
                if (a->id != MARKET_ID) ids.push_back(a->id);
            for (const App* a : apps)
                if (a->id == MARKET_ID) ids.push_back(a->id);  // itself the last
            rows_.push_back({T("update_all"), Tf("count", static_cast<int>(ids.size())), Icon::Update,
                             [this, ids] { updateAll(ids, 0); }, ""});
        }
        if (filter_ == Filter::All && !filtered(Filter::Popular, "").empty())
            rows_.push_back({T("popular"), "", Icon::Popular, list(Filter::Popular, ""), ""});
        if (filter_ == Filter::Category && category_ == "games")
            rows_.push_back({T("web_games"), T("web_games_sub"), Icon::Web, [this] { open(Screen::Web); }, ""});
        for (const App* a : apps) {
            const State s = stateOf(*a);
            const Compatibility c = compatibility(*a, device_);
            const Icon icon = !offered(s, c) ? Icon::Info : s == State::Update ? Icon::Update : s != State::None ? Icon::Check : Icon::Download;
            const std::string id = a->id;
            const std::string text = filter_ == Filter::News      ? newsText(*a, lang_)
                                     : filter_ == Filter::Popular ? Tf("downloads", numberText(a->downloads).c_str())
                                                                  : rowText(*a, s, c, lang_);
            rows_.push_back({pick(a->name, lang_), text, icon, [this, id] {
                listPage_ = pager_ ? pager_->page() : 0;
                appId_ = id;
                open(Screen::Detail);
            }, a->icon, -1, id});
        }
        if (filter_ == Filter::Search)
            for (const auto& g : WEB_GAMES)
                if (hasWords(std::string(T("web_games")) + " " + g.name + " " + T(g.text), category_))
                    rows_.push_back({g.name, T(g.text), Icon::Web, [this, g] { openWeb(g.url); }, ""});
        listIds_.clear();
        for (const App* a : apps) listIds_.push_back(a->id);
        if (rows_.empty() && filter_ == Filter::Search) {
            rows_.push_back({T("not_found"), "", Icon::None, nullptr, ""});
            rows_.push_back({T("search_again"), "", Icon::Search, [this] { search(); }, ""});
            rows_.push_back({T("add_app"), T("add_app_sub"), Icon::Plus, [this] { showAddress(T("add_app_text"), addAppUrl()); }, ""});
        }
        if (rows_.empty()) rows_.push_back({T("empty"), "", Icon::None, nullptr, ""});
    }
}

// The panel of the firmware below the page keeps its own colours.
void Ui::clearPage() {
    ClearScreen();
    if (isDark()) FillArea(0, 0, width_, height_, paper());
}

void Ui::draw() {
    if (task_) return;  // the system progress window is on top
    width_ = ScreenWidth();
    height_ = ScreenHeight() - PanelHeight();
    margin_ = width_ / 25;
    headerH_ = height_ / 9;
    footerH_ = height_ / 11;
    if (!titleFont) {
        titleFont = OpenFont(DEFAULTFONTB, height_ / 25, 1);
        rowFont = OpenFont(DEFAULTFONT, height_ / 34, 1);
        subFont = OpenFont(DEFAULTFONT, height_ / 42, 1);
        subBoldFont = OpenFont(DEFAULTFONTB, height_ / 42, 1);
    }
    buttons_.clear();
    buildRows();
    const int count = static_cast<int>(rows_.size());
    rowH_ = height_ / 9;
    if (screen_ == Screen::Main && count)  // the main menu always fits on one page
        rowH_ = std::min(height_ / 11, (height_ - headerH_ - footerH_) / count);
    const int page = pager_ ? pager_->page() : startPage_;
    startPage_ = 0;
    pager_.reset(new Pager(headerH_, pagerBottom(headerH_, height_, footerH_, rowH_, count), rowH_, count));
    for (int i = 0; i < page; ++i) pager_->next();
    if (!showId_.empty())
        for (int i = 0; i < count; ++i)
            if (rows_[i].id == showId_) {
                pager_->show(i);
                if (keys_) focus_ = i - pager_->first();  // every row can be chosen when there are applications
            }
    showId_.clear();

    clearPage();
    starSpot_ = Spot{};
    drawHeader();
    if (screen_ == Screen::Detail) drawDetail();
    if (screen_ == Screen::About) drawAbout();
    if (screen_ == Screen::Shots) drawShot();
    if (screen_ == Screen::Address) drawAddress();
    if (screen_ == Screen::Comments) drawComments();
    spots_.clear();
    for (int i = pager_->first(); i < std::min(count, pager_->first() + pager_->perPage()); ++i) {
        drawRow(i);
        if (rows_[i].action) spots_.push_back({0, headerH_ + (i - pager_->first()) * rowH_, width_, rowH_, rows_[i].action, false});
    }
    if (screen_ == Screen::Main) drawBar();
    for (const Button& b : buttons_)
        if (b.action) spots_.push_back({b.x, b.y, b.w, b.h, b.action, b.icon == Icon::None});
    if (starSpot_.action) spots_.push_back(starSpot_);
    std::stable_sort(spots_.begin(), spots_.end(),
                     [](const Spot& a, const Spot& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    if (searchable()) {  // the last one for the keys, so that they start in the list
        const int s = headerH_ / 2;
        spots_.push_back({width_ - 2 * margin_ - s, 0, s + 2 * margin_, headerH_ - 3, [this] { search(); }, false});
    }
    focus_ = std::min(focus_, static_cast<int>(spots_.size()) - 1);
    drawFocus(ink(), false);
    if (pager_->pageCount() > 1) drawFooter(pager_->page(), pager_->pageCount());
    DrawPanel(nullptr, "", nullptr, -1);
    FullUpdate();
}

void Ui::drawFooter(int page, int count) {
    const int fy = height_ - footerH_, s = footerH_ / 2;
    FillArea(0, fy, width_, 2, ink());
    drawIcon(Icon::Back, margin_, fy + (footerH_ - s) / 2, s, ink());
    drawIcon(Icon::Next, width_ - margin_ - s, fy + (footerH_ - s) / 2, s, ink());
    const std::string text = std::to_string(page + 1) + " / " + std::to_string(count);
    SetFont(rowFont, ink());
    DrawTextRect(0, fy, width_, footerH_, text.c_str(), ALIGN_CENTER | VALIGN_MIDDLE);
}

void Ui::drawBar() {
    const int y = height_ - footerH_, half = width_ / 2, s = footerH_ * 9 / 20, gap = margin_ / 2;
    FillArea(0, y, width_, 2, ink());
    FillArea(half, y + footerH_ / 5, 2, footerH_ * 3 / 5, faint());
    auto part = [&](int x, Icon icon, const char* key, std::function<void()> action) {
        SetFont(rowFont, ink());
        const std::string text = T(key);
        const int w = std::min(StringWidth(text.c_str()) + 2, half - s - gap - margin_), left = x + (half - s - gap - w) / 2;
        drawIcon(icon, left, y + (footerH_ - s) / 2, s, ink());
        DrawTextRect(left + s + gap, y, w, footerH_, text.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
        spots_.push_back({x, y + 2, half, footerH_ - 2, std::move(action), false});
    };
    part(0, Icon::More, "more", [this] { open(Screen::More); });
    part(half, Icon::Exit, "exit_app", [] { CloseApp(); });
}

void Ui::drawHeader() {
    const bool adding = screen_ == Screen::Address && addressFrom_ == Screen::More;
    const bool web = screen_ == Screen::Web || (screen_ == Screen::Address && addressFrom_ == Screen::Web);
    const bool feedback = screen_ == Screen::Feedback || screen_ == Screen::Address || screen_ == Screen::Comments ||
                          screen_ == Screen::Rate;
    const App* app = screen_ == Screen::Detail || screen_ == Screen::Shots ? catalog_.find(appId_) : nullptr;
    const std::string title = screen_ == Screen::Main     ? T("title")
                              : screen_ == Screen::More   ? T("more")
                              : screen_ == Screen::About  ? T("about")
                              : screen_ == Screen::Settings ? T("settings")
                              : screen_ == Screen::Groups ? T("menu_groups")
                              : screen_ == Screen::Group  ? group_
                              : web                       ? T("web_games")
                              : adding                    ? T("add_app")
                              : screen_ == Screen::Rate   ? T("rate")
                              : feedback ? T(feedbackId_ == MARKET_ID ? "feedback" : "reviews")
                              : app                       ? pick(app->name, lang_)
                              : filter_ == Filter::All    ? T("all_apps")
                              : filter_ == Filter::Updates   ? T("updates")
                              : filter_ == Filter::News      ? T("whats_new")
                              : filter_ == Filter::Popular   ? T("popular")
                              : filter_ == Filter::Search    ? Tf("search_title", category_.c_str())
                              : filter_ == Filter::Installed ? T("installed_apps")
                              : filter_ == Filter::Unsuitable ? T("unsuitable")
                                                             : categoryName(category_);
    const int s = headerH_ / 2, iy = (headerH_ - s) / 2;
    SetFont(titleFont, ink());
    if (searchable()) drawIcon(Icon::Search, width_ - margin_ - s * 4 / 5, iy + s / 10, s * 4 / 5, ink());
    if (screen_ == Screen::Main) {  // the icon and the name together in the middle
        const int gap = margin_ / 2, room = width_ - 4 * margin_ - 3 * s - gap;
        const int w = std::min(StringWidth(title.c_str()) + 2, room), x = (width_ - s - gap - w) / 2;
        drawIcon(Icon::App, x, iy, s, ink());
        DrawTextRect(x + s + gap, 0, w, headerH_, title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    } else {
        const int x = margin_ * 2 + s;
        drawIcon(Icon::Back, margin_, iy, s, ink());
        DrawTextRect(x, 0, width_ - x - margin_ - (searchable() ? s + margin_ : 0), headerH_, title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    }
    FillArea(0, headerH_ - 3, width_, 3, ink());
}

void Ui::drawStars(int x, int y, int size, int stars) {
    for (int i = 0; i < 5; ++i) drawIcon(i < stars ? Icon::Star : Icon::New, x + i * size * 9 / 8, y, size, ink());
}

void Ui::drawRow(int index) {
    const Row& row = rows_[index];
    const int y = headerH_ + (index - pager_->first()) * rowH_, s = rowH_ * 9 / 20;
    const int big = rowH_ * 3 / 5, small = rowH_ / 3;
    const int star = rowH_ * 3 / 10, starsW = star * 11 / 2;
    const bool own = drawAppIcon(row.appIcon, margin_, y + (rowH_ - big) / 2, big);
    if (own) drawIcon(row.icon, width_ - margin_ - small, y + (rowH_ - small) / 2, small, ink());
    else drawIcon(row.icon, margin_, y + (rowH_ - s) / 2, s, ink());
    const int x = own ? margin_ * 3 / 2 + big : row.icon == Icon::None ? margin_ : margin_ * 2 + s;
    const int w = width_ - x - margin_ - (own ? small + margin_ / 2 : row.toggle >= 0 ? rowH_ * 6 / 7 + margin_ / 2 : row.stars >= 0 ? starsW + margin_ / 2 : row.count >= 0 ? rowH_ : 0);
    if (row.stars >= 0) drawStars(width_ - margin_ - starsW, y + (rowH_ - star) / 2, star, row.stars);
    if (row.count >= 0) {
        SetFont(rowFont, row.fresh ? ink() : muted());
        DrawTextRect(width_ - margin_ - rowH_, y, rowH_, rowH_, ((row.fresh ? "+" : "") + std::to_string(row.count)).c_str(), ALIGN_RIGHT | VALIGN_MIDDLE);
    }
    if (row.toggle >= 0) {
        const int size = rowH_ * 6 / 7;
        drawIcon(row.toggle ? Icon::On : Icon::Off, width_ - margin_ - size, y + (rowH_ - size) / 2, size, ink());
    }
    SetFont(rowFont, row.action ? ink() : muted());
    if (row.subtitle.empty()) {
        DrawTextRect(x, y, w, rowH_, row.title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    } else {
        DrawTextRect(x, y + rowH_ / 10, w, rowH_ / 2, row.title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
        SetFont(subFont, muted());
        DrawTextRect(x, y + rowH_ * 11 / 20, w, rowH_ * 7 / 20, row.subtitle.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    }
    DrawLine(margin_, y + rowH_ - 1, width_ - margin_, y + rowH_ - 1, faint());
}

void Ui::drawDetail() {
    const App* app = catalog_.find(appId_);
    if (!app) return;
    const State state = stateOf(*app);
    const Compatibility c = compatibility(*app, device_);
    const int bh = height_ / 11, by = height_ - margin_ - bh, gap = margin_ / 2;
    const bool present = state != State::None && app->id != MARKET_ID;
    const int tiles = height_ / 9, bottom = by - gap - tiles;  // the row of buttons with icons
    const int side = height_ / 9;
    int left = margin_, w = width_ - 2 * margin_, y = headerH_ + margin_;
    auto text = [&](ifont* font, int color, const std::string& s, int below) {
        const int room = bottom - margin_ / 2 - y;  // never over the buttons
        if (s.empty() || room < height_ / 40) return;
        SetFont(font, color);
        int h = TextRectHeight(w, s.c_str(), ALIGN_LEFT);
        if (h > room) {
            SetFont(subFont, color);
            h = std::min(room, TextRectHeight(w, s.c_str(), ALIGN_LEFT));
        }
        DrawTextRect(left, y, w, h, s.c_str(), ALIGN_LEFT);
        y += h + below;
    };
    if (drawAppIcon(app->icon, left, y, side)) {
        left += side + margin_ * 3 / 4;
        w -= side + margin_ * 3 / 4;
    }
    // the name is in the header; what the application is stands here, unless the text below says only the same
    if (!app->description.empty()) text(rowFont, ink(), pick(app->summary, lang_), margin_ / 4);
    std::string facts = Tf("version", app->version.c_str());
    if (c.build) facts += " · " + sizeText(c.build->size);
    facts += " · " + app->license;
    text(subFont, muted(), facts, 0);
    const std::string day = dayText(app->released);
    std::string release = day.empty() ? "" : Tf("released", day.c_str());
    text(subFont, muted(), app->author, release.empty() ? margin_ / 2 : 0);
    if (!release.empty()) text(subFont, muted(), release, margin_ / 2);
    left = margin_;
    w = width_ - 2 * margin_;
    y = std::max(y, headerH_ + margin_ + side + margin_ / 2);
    {  // the stars and the downloads on one line; a tap on it rates the application
        const int star = height_ / 34, x = left + star * 11 / 2 + margin_ / 2;
        drawStars(left, y, star, (ratingTenths(*app) + 5) / 10);
        std::string numbers = ratingText(*app);
        if (numbers.empty()) numbers = T("not_rated");
        if (app->downloads) numbers += " · " + Tf("downloads", numberText(app->downloads).c_str());
        SetFont(rowFont, ink());
        DrawTextRect(x, y - star / 4, left + w - x, star * 3 / 2, numbers.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
        const std::string id = app->id;
        if (state != State::None && !device_.model.empty())
            starSpot_ = {0, y - margin_ / 2, width_, star + margin_, [this, id] { openRate(id); }, false};
        y += star + margin_ * 3 / 4;
    }
    const Languages languages = languageNames(app->languages, lang_, 2);
    const bool known = !app->languages.empty();
    const std::string confirmed = confirmedModels(*app, 6);
    text(rowFont, ink(), fitText(c), margin_ / 4);
    text(subFont, muted(), readersText(*app, device_.platform), known || !confirmed.empty() ? margin_ / 8 : margin_ / 2);
    if (!confirmed.empty()) text(subFont, muted(), Tf("confirmed", confirmed.c_str()), known ? margin_ / 8 : margin_ / 2);
    if (known) {  // on one line, the language of the reader in bold
        const int h = height_ / 34;
        int x = left;
        auto part = [&](ifont* font, int color, const std::string& s) {
            if (s.empty()) return;
            SetFont(font, color);
            DrawTextRect(x, y, left + w - x, h, s.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
            x += StringWidth(s.c_str());
        };
        part(subFont, muted(), Tf("languages", ""));
        part(subBoldFont, ink(), languages.own);
        part(subFont, muted(), (languages.own.empty() || languages.others.empty() ? "" : languages.others[0] == '+' ? " " : ", ") + languages.others);
        y += h + margin_ / 2;
    }
    FillArea(margin_, y, w, 1, faint());
    y += margin_ / 2;
    if (state == State::Changed) text(subFont, ink(), Tf("changed_note", app->version.c_str()), margin_ / 2);
    if (state == State::Manual) text(subFont, ink(), Tf("manual_note", app->version.c_str()), margin_ / 2);
    if (present && waiting_.count(app->id)) text(subFont, ink(), T("restart_hint"), margin_ / 2);
    const std::string here = app->id == MARKET_ID ? MK_VERSION : installer_.version(*app);
    if (!here.empty() && here != app->version)
        text(subFont, ink(), Tf("installed_version", here.c_str()), margin_ / 2);
    // gone back from the version of the catalogue, see Installer::restore
    const bool held = present && state == State::Installed && compareVersions(here, app->version) < 0;
    if (held) text(subFont, ink(), Tf("held_note", app->version.c_str()), margin_ / 2);
    // what an update brings is the first thing to read; the notes of the author are in the language of the author
    const std::string news = !app->news.empty()    ? Tf("news", pick(app->news, lang_).c_str())
                             : !app->notes.empty() ? Tf("author_notes", app->notes.c_str())
                                                   : "";
    if (state == State::Update) text(rowFont, ink(), news, margin_);
    const std::string description = app->description.empty() ? pick(app->summary, lang_) : pick(app->description, lang_);
    text(rowFont, ink(), description, margin_);
    if (state != State::Update) text(rowFont, ink(), news, margin_);
    text(subFont, muted(), app->source, 0);

    // Always the same buttons at the same places; what cannot be used now is gray.
    const std::string id = app->id;
    const bool market = id == MARKET_ID;
    // the application is looked up again: the catalogue may be another one by the time of the tap
    auto on = [&](bool usable, void (Ui::*action)(const App&)) {
        return usable ? std::function<void()>([this, id, action] {
            if (const App* a = catalog_.find(id)) (this->*action)(*a);
        }) : nullptr;
    };
    const int tile = (width_ - 2 * margin_) / 4;
    int column = 0;
    auto small = [&](Icon icon, const std::string& label, std::function<void()> action) {
        buttons_.push_back({margin_ + tile * column++, bottom, tile, tiles, label, false, std::move(action), icon});
    };
    FillArea(margin_, bottom - 1, width_ - 2 * margin_, 1, faint());
    small(Icon::Picture, Tf("pictures", static_cast<int>(app->shots.size())), on(!app->shots.empty(), &Ui::showShots));
    const int count = reviewCount(*app);
    small(Icon::Reviews, T("reviews") + (count ? ": " + std::to_string(count) : std::string()), [this, id] { openFeedback(id); });
    small(Icon::Undo, T("older_version"), on(present && !installer_.previous(id).empty(), &Ui::askGoBack));
    small(Icon::Trash, T("remove"), on(present && installer_.installed().count(id), &Ui::askRemove));
    const bool fresh = state == State::None || state == State::Update;  // the installation is what one wants here
    const int half = (width_ - 2 * margin_ - gap) / 2;
    buttons_.push_back({margin_, by, half, bh,
                        T(state == State::Update || held                       ? "update"
                          : state == State::None || state == State::Manual ? "install"
                                                                             : "reinstall"),
                        fresh, on(c.build && !(market && state == State::Installed), &Ui::install)});
    buttons_.push_back({margin_ + half + gap, by, half, bh, T("launch"), !fresh, on(present && app->menu.size() <= 2, &Ui::launch)});
    drawButtons();
}

void Ui::showShots(const App& app) {
    std::vector<Shot> missing;
    for (const Shot& s : app.shots)
        if (!fileExistsOnDisk(SHOTS + "/" + s.sha256)) missing.push_back(s);
    shot_ = 0;
    if (missing.empty()) return open(Screen::Shots);
    if (!online()) return;
    run(T("downloading_pictures"), [missing](Task& t, std::string& err) {
        Http http;
        http.setCancel(&t.cancel);
        makeDirs(SHOTS);
        for (const Shot& s : missing) {
            HttpResponse r;
            if (!http.request("GET", s.url, {}, "", 60, r, err)) return false;
            if (r.code != 200) {
                err = "HTTP " + std::to_string(r.code);
                return false;
            }
            Picture p;
            if (sha256Hex(r.body) != s.sha256 || !decodePicture(r.body, p)) {
                err = "sha256";
                return false;
            }
            if (!writeFileAtomic(SHOTS + "/" + s.sha256, r.body)) {
                err = "write: picture";
                return false;
            }
        }
        return true;
    }, [this](bool ok, const std::string& err) {
        if (ok) return open(Screen::Shots);
        draw();
        error(err);
    });
}

void Ui::drawShot() {
    const App* app = catalog_.find(appId_);
    if (!app || app->shots.empty()) return;
    const int count = static_cast<int>(app->shots.size());
    shot_ = std::max(0, std::min(shot_, count - 1));
    const int bottom = height_ - (count > 1 ? footerH_ : 0), gap = margin_ / 4;
    std::string file;
    Picture p;
    if (readFile(SHOTS + "/" + app->shots[shot_].sha256, file) && decodePicture(file, p))
        drawPicture(p, margin_, headerH_ + gap, width_ - 2 * margin_, bottom - headerH_ - 2 * gap);
    if (count > 1) drawFooter(shot_, count);
}

void Ui::drawAbout() {
    const std::string text = Tf("about_text", MK_VERSION, orUnknown(GetDeviceModel()).c_str(),
                                orUnknown(GetSoftwareVersion()).c_str(), catalogName(catalog_).c_str(),
                                std::max(0LL, freeSpace()) / (1024 * 1024));
    SetFont(rowFont, ink());
    DrawTextRect(margin_, headerH_ + margin_, width_ - 2 * margin_, height_ - headerH_ - 2 * margin_, text.c_str(),
                 ALIGN_LEFT);

    const App* market = catalog_.find(MARKET_ID);
    const int h = height_ / 11;  // as in the details of an application
    Button b = {margin_, height_ - margin_ - h, width_ - 2 * margin_, h, "", true, nullptr};
    if (market && stateOf(*market) == State::Update && compatibility(*market, device_).build) {
        b.text = Tf("update_to", market->version.c_str());
        b.action = [this] {
            if (const App* a = catalog_.find(MARKET_ID)) install(*a);
        };
        const std::string news = pick(market->news, lang_);
        if (!news.empty()) {
            SetFont(subFont, ink());
            const int nh = rowH_ * 3 / 2;
            DrawTextRect(margin_, b.y - h * 3 / 4 - nh - margin_, b.w, nh, Tf("news", news.c_str()).c_str(), ALIGN_LEFT | VALIGN_BOTTOM);
        }
        buttons_.push_back(b);
    }
    const int fh = h * 3 / 4, bottom = buttons_.empty() ? height_ - margin_ : b.y - margin_ / 2;
    buttons_.push_back({margin_, bottom - fh, b.w, fh, T("feedback"), false, [this] { openFeedback(MARKET_ID); }});
    drawButtons();
}

// The browser is another task: the market goes on below it and is there again when it is closed.
void Ui::openWeb(const std::string& url) {
    if (!online()) return;
    draw();  // instead of the message about connecting
    int rc = -1;
    for (const char* browser : {"/usr/bin/browser.app", "/ebrmain/bin/browser.app"})
        if (rc != 0 && fileExistsOnDisk(browser)) rc = OpenBook(browser, url.c_str(), 0);
    appLog("browser rc=%d: %s", rc, url.c_str());
    if (rc != 0) showAddress(T("web_failed"), url);
}

void Ui::openFeedback(const std::string& appId) {
    feedbackId_ = appId;
    feedbackFrom_ = screen_;
    open(Screen::Feedback);
}

void Ui::openRate(const std::string& appId) {
    feedbackId_ = appId;
    rateFrom_ = screen_;
    open(Screen::Rate);
}

bool Ui::confirmedHere(const std::string& appId) {
    std::string saved;
    readFile(WORKS_PATH, saved);
    std::istringstream lines(saved);
    for (std::string id, model; lines >> id >> model;)
        if (id == appId) return true;
    return false;
}

void Ui::addOwnConfirmations(Catalog& catalog) {
    std::string saved;
    readFile(WORKS_PATH, saved);
    std::istringstream lines(saved);
    for (std::string id, model; lines >> id >> model;)
        for (App& a : catalog.apps)
            if (a.id == id) a.confirmed.insert({model, 1});
    const auto rated = ratedHere();
    for (App& a : catalog.apps) {
        const auto r = rated.find(a.id);
        if (r != rated.end() && r->second.stars && !ratingCount(a)) a.stars[r->second.stars - 1] = 1;
    }
}

void Ui::askConfirm(const std::string& appId) {
    const App* a = catalog_.find(appId);
    if (device_.model.empty() || !a) return showForm(Feedback::Works, "works_text");
    dialog(ICON_QUESTION, Tf("works_ask", pick(a->name, lang_).c_str(), orUnknown(GetDeviceModel()).c_str()), T("works_send"), T("cancel"),
           nullptr, [this, appId](int b) {
        if (b == 1) sendConfirmation(appId, false);
        else draw();
    });
}

void Ui::askUndoConfirm(const std::string& appId) {
    const App* a = catalog_.find(appId);
    if (!a) return;
    dialog(ICON_QUESTION, Tf("works_undo_ask", pick(a->name, lang_).c_str()), T("works_undo"), T("close"), nullptr, [this, appId](int b) {
        if (b == 1) sendConfirmation(appId, true);
        else draw();
    });
}

bool Ui::readSecret(std::string& secret) {
    if (readFile(SECRET_PATH, secret) && secret.size() >= 32) return true;
    char random[16];
    std::ifstream source("/dev/urandom", std::ios::binary);
    if (!source.read(random, sizeof random)) {
        error("read: urandom");
        return false;
    }
    secret = sha256Hex(std::string(random, sizeof random));
    if (makeDirs(CONFIG) && writeFileAtomic(SECRET_PATH, secret)) return true;
    error("write: secret");
    return false;
}

void Ui::askRate(const std::string& appId, int stars) {
    const App* a = catalog_.find(appId);
    if (!a) return;
    if (stars && stars == ratedHere()[appId].stars) return back();  // nothing changes
    const std::string name = pick(a->name, lang_);
    dialog(ICON_QUESTION, stars ? Tf("rate_ask", name.c_str(), stars) : Tf("rate_undo_ask", name.c_str()), T(stars ? "rate_send" : "rate_undo"),
           T("cancel"), nullptr, [this, appId, stars](int b) {
        if (b == 1) sendRating(appId, stars);
        else draw();
    });
}

void Ui::sendRating(const std::string& appId, int stars) {
    const App* a = catalog_.find(appId);
    std::string secret;
    if (!a || !readSecret(secret) || !online()) return;
    const int round = ratedHere()[appId].round + 1;
    const std::string body = rating(appId, appId == MARKET_ID ? MK_VERSION : installer_.version(*a), device_, secret, stars, round);
    appLog("rating %d, round %d: %s", stars, round, appId.c_str());
    run(T("rate_sending"), [body](Task& t, std::string& err) {
        Http http;
        http.setCancel(&t.cancel);
        HttpResponse r;
        if (!http.request("POST", WORKS_URL, {"Content-Type: text/plain", "Firebase: no"}, body, 30, r, err)) return false;
        if (r.code != 200) err = "HTTP " + std::to_string(r.code);
        return r.code == 200;
    }, [this, appId, stars, round](bool ok, const std::string& err) {
        if (!ok) {
            draw();
            return error(err);
        }
        auto rated = ratedHere();
        const int before = rated[appId].stars;
        rated[appId].round = round;
        rated[appId].stars = stars;
        std::string now;
        for (const auto& r : rated) now += r.first + " " + std::to_string(r.second.round) + " " + std::to_string(r.second.stars) + "\n";
        if (!writeFileAtomic(RATED_PATH, now)) appLog("cannot write %s", RATED_PATH.c_str());
        for (App& app : catalog_.apps) {  // shown at once, the collected ones come with the next catalogue
            if (app.id != appId) continue;
            if (before && app.stars[before - 1]) --app.stars[before - 1];
            if (stars) ++app.stars[stars - 1];
        }
        back();
        info(ICON_INFORMATION, T(stars ? "rate_thanks" : "rate_undone"));
    });
}

void Ui::sendConfirmation(const std::string& appId, bool undo) {
    const App* a = catalog_.find(appId);
    if (!a) return;
    std::string secret;
    if (!readSecret(secret) || !online()) return;
    const std::string body = confirmation(appId, appId == MARKET_ID ? MK_VERSION : installer_.version(*a), device_, secret, undo);
    appLog("confirmation%s: %s", undo ? " taken back" : "", appId.c_str());
    run(T(undo ? "works_undoing" : "works_sending"), [body](Task& t, std::string& err) {
        Http http;
        http.setCancel(&t.cancel);
        HttpResponse r;
        // Firebase: no - it need not go to phones through Google
        if (!http.request("POST", WORKS_URL, {"Content-Type: text/plain", "Firebase: no"}, body, 30, r, err)) return false;
        if (r.code != 200) err = "HTTP " + std::to_string(r.code);
        return r.code == 200;
    }, [this, appId, undo](bool ok, const std::string& err) {
        if (!ok) {
            draw();
            if (undo) return error(err);
            if (err == "cancelled") return;
            appLog("error: %s", err.c_str());
            return dialog(ICON_ERROR, T("works_failed"), T("works_phone"), T("close"), nullptr, [this, appId](int b) {
                feedbackId_ = appId;
                if (b == 1) showForm(Feedback::Works, "works_text");
                else draw();
            });
        }
        std::string saved, now;
        readFile(WORKS_PATH, saved);
        std::istringstream lines(saved);
        for (std::string id, model; lines >> id >> model;)
            if (id != appId) now += id + " " + model + "\n";
        if (!undo) now += appId + " " + device_.model + "\n";
        writeFileAtomic(WORKS_PATH, now);
        if (undo) {
            for (App& a : catalog_.apps)
                if (a.id == appId && a.confirmed.count(device_.model) && --a.confirmed[device_.model] < 1) a.confirmed.erase(device_.model);
        } else {
            addOwnConfirmations(catalog_);
        }
        draw();
        info(ICON_INFORMATION, T(undo ? "works_undone" : "works_thanks"));
    });
}

void Ui::showForm(Feedback kind, const char* text) {
    const App* a = catalog_.find(feedbackId_);
    const std::string version = feedbackId_ == MARKET_ID ? MK_VERSION : a ? installer_.version(*a) : "";
    const char* model = GetDeviceModel();
    const char* firmware = GetSoftwareVersion();
    showAddress(T(text), feedbackUrl(kind, a ? pick(a->name, "en") : feedbackId_, version, model ? model : "", firmware ? firmware : ""));
}

bool Ui::askWorks() {
    std::string saved, now;
    std::map<std::string, long long> since;
    readFile(ASKED_PATH, saved);
    std::istringstream lines(saved);
    long long t = 0;
    for (std::string id; lines >> id >> t;) since[id] = t;
    std::vector<std::string> present, doubtful;
    for (const auto& r : installer_.installed()) {
        const App* a = catalog_.find(r.first);
        if (!a || a->id == MARKET_ID) continue;
        present.push_back(a->id);
        if (compatibility(*a, device_).fit == Fit::Likely && stateOf(*a) != State::None) doubtful.push_back(a->id);
    }
    const std::string id = askAbout(since, present, doubtful, std::time(nullptr));
    for (const auto& s : since) now += s.first + " " + std::to_string(s.second) + "\n";
    // without the note it would ask again at every start
    if (now != saved && !(makeDirs(CONFIG), writeFileAtomic(ASKED_PATH, now))) return false;
    const App* app = catalog_.find(id);
    if (!app) return false;
    dialog(ICON_QUESTION, Tf("ask_works", pick(app->name, lang_).c_str()), T("works_yes"), T("works_no"), T("close"), [this, id](int b) {
        feedbackId_ = id;
        if (b == 1) askConfirm(id);
        else if (b == 2) showForm(Feedback::Bug, "bug_text");
        else draw();
    });
    return true;
}

bool Ui::searchable() const {
    return screen_ == Screen::Main || (screen_ == Screen::List && (filter_ == Filter::All || filter_ == Filter::Search));
}

void Ui::search() {
    const std::string last = screen_ == Screen::List && filter_ == Filter::Search ? category_ : "";
    std::snprintf(typed, sizeof typed, "%s", last.c_str());
    typing_ = true;
    typedDone = [this](const std::string& words) {
        typing_ = false;
        if (words.empty()) return draw();
        filter_ = Filter::Search;
        category_ = words;
        open(Screen::List);
    };
    OpenKeyboard(T("search"), typed, 40, KBD_NORMAL, typedTrampoline);
}

void Ui::showAddress(const std::string& text, const std::string& url) {
    if (!makeQr(url, addressQr_)) return;  // feedbackUrl keeps to what fits
    appLog("feedback: %s", url.c_str());
    addressText_ = text;
    addressFrom_ = screen_;
    open(Screen::Address);
}

void Ui::drawAddress() {
    const int w = width_ - 2 * margin_, gap = margin_ / 2, top = headerH_ + margin_, bottom = height_ - margin_;
    const int hintH = height_ / 18, cells = addressQr_.size + 2 * QR_QUIET;
    SetFont(rowFont, ink());
    int textH = TextRectHeight(w, addressText_.c_str(), ALIGN_LEFT);
    if (textH > (bottom - top) / 2) {  // the code needs its half
        SetFont(subFont, ink());
        textH = std::min(TextRectHeight(w, addressText_.c_str(), ALIGN_LEFT), (bottom - top) / 2);
    }
    DrawTextRect(margin_, top, w, textH, addressText_.c_str(), ALIGN_LEFT);
    const int qrTop = top + textH + gap, room = bottom - hintH - qrTop;
    const int cell = std::max(1, std::min(w * 3 / 4, room) / cells);  // whole pixels: sharp edges
    const int x0 = (width_ - cell * cells) / 2 + cell * QR_QUIET;
    const int y0 = qrTop + (room - cell * cells) / 2 + cell * QR_QUIET;
    // always dark on light with its quiet zone: many phones do not read an inverted code
    FillArea(x0 - cell * QR_QUIET, y0 - cell * QR_QUIET, cell * cells, cell * cells, inverted() ? BLACK : WHITE);
    for (int y = 0; y < addressQr_.size; ++y)
        for (int x = 0; x < addressQr_.size; ++x)
            if (addressQr_.at(x, y)) FillArea(x0 + x * cell, y0 + y * cell, cell, cell, inverted() ? WHITE : BLACK);
    SetFont(subFont, muted());
    DrawTextRect(margin_, bottom - hintH, w, hintH, T("address_hint"), ALIGN_CENTER | VALIGN_MIDDLE);
}

// As many whole comments on a page as fit; the pages are counted anew each time, there are only a few comments.
void Ui::drawComments() {
    const App* app = catalog_.find(feedbackId_);
    if (!app) return;
    const int w = width_ - 2 * margin_, top = headerH_ + margin_ / 2, bottom = height_ - footerH_, gap = margin_ / 2;
    const int headH = height_ / 32;
    int page = 0, y = top;
    for (const Comment& c : app->comments) {
        SetFont(rowFont, ink());
        const int textH = std::min(TextRectHeight(w, c.text.c_str(), ALIGN_LEFT), bottom - top - headH - gap);
        if (y > top && y + headH + textH + gap > bottom) {
            ++page;
            y = top;
        }
        if (page == commentPage_) {
            DrawTextRect(margin_, y + headH, w, textH, c.text.c_str(), ALIGN_LEFT);
            SetFont(subFont, muted());
            DrawTextRect(margin_, y, w, headH, commentHeader(c).c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
            DrawLine(margin_, y + headH + textH + gap / 2, width_ - margin_, y + headH + textH + gap / 2, faint());
        }
        y += headH + textH + gap;
    }
    commentPages_ = page + 1;
    if (commentPages_ > 1) drawFooter(commentPage_, commentPages_);
}

void Ui::drawButtons() {
    const int line = 3, r = margin_ / 4;
    for (const Button& b : buttons_) {
        const int color = b.action ? ink() : faint();
        if (b.icon != Icon::None) {
            // a gray circle, as in the notification panel of PocketBook
            const int size = b.h * 11 / 20, text = b.h * 3 / 10, top = b.y + b.h - size - text, icon = size * 5 / 8;
            const int inside = b.action ? shade(CIRCLE) : paper();
            FillArea(b.x, b.y, b.w, b.h, paper());
            fillRound(b.x + (b.w - size) / 2, top, size, size, size / 2, line, b.action ? shade(CIRCLE) : faint(), inside);
            drawIcon(b.icon, b.x + (b.w - icon) / 2, top + (size - icon) / 2, icon, color, inside);
            SetFont(subFont, color);
            DrawTextRect(b.x, top + size, b.w, text, b.text.c_str(), ALIGN_CENTER | VALIGN_MIDDLE | DOTS);
            continue;
        }
        const bool full = b.strong && b.action;
        fillRound(b.x, b.y, b.w, b.h, r, line, color, full ? ink() : paper());
        SetFont(rowFont, full ? paper() : color);
        DrawTextRect(b.x, b.y, b.w, b.h, b.text.c_str(), ALIGN_CENTER | VALIGN_MIDDLE);
    }
}

void Ui::turn(int step) {
    if (screen_ == Screen::Shots) {
        const App* app = catalog_.find(appId_);
        const int next = shot_ + step;
        if (!app || next < 0 || next >= static_cast<int>(app->shots.size())) return;
        shot_ = next;
        return draw();
    }
    if (screen_ == Screen::Comments) {
        if (commentPage_ + step < 0 || commentPage_ + step >= commentPages_) return;
        commentPage_ += step;
        return draw();
    }
    if (screen_ == Screen::Detail) {  // the application before or after this one in the list
        const std::string id = neighbour(listIds_, appId_, step);
        if (!catalog_.find(id)) return;
        appId_ = id;
        return open(Screen::Detail);
    }
    if (!pager_ || pager_->pageCount() < 2) return;
    const int before = pager_->page();
    if (step < 0) pager_->prev();
    else pager_->next();
    if (pager_->page() == before) return;
    if (keys_) focus_ = 0;
    draw();
}

void Ui::key(int code) {
    switch (code) {
        case IV_KEY_BACK: return back();
        case IV_KEY_HOME: return CloseApp();
        case IV_KEY_MENU:
            return open(screen_ == Screen::Main ? Screen::More : Screen::Main);
        case IV_KEY_PREV:
        case IV_KEY_PREV2:
        case IV_KEY_LEFT: return turn(-1);
        case IV_KEY_NEXT:
        case IV_KEY_NEXT2:
        case IV_KEY_RIGHT: return turn(1);
        case IV_KEY_UP: return moveFocus(-1);
        case IV_KEY_DOWN: return moveFocus(1);
        case IV_KEY_OK:
            if (focus_ >= 0) press(focus_);
            else moveFocus(1);  // shows what the next press would do
            return;
        default: return;
    }
}

void Ui::moveFocus(int step) {
    keys_ = true;
    const int count = static_cast<int>(spots_.size());
    if (!count) return turn(step);  // a picture
    const int next = focus_ < 0 ? (step > 0 ? 0 : count - 1) : focus_ + step;
    if (next < 0 || next >= count) {  // over the edge: the next page of the list, not the next application
        if (!pager_ || pager_->pageCount() < 2) return;
        if (step < 0 && pager_->page() == 0) return;
        turn(step);
        if (step > 0) return;
        drawFocus(paper(), true);
        focus_ = static_cast<int>(spots_.size()) - (searchable() ? 2 : 1);
        return drawFocus(ink(), true);
    }
    drawFocus(paper(), true);
    focus_ = next;
    drawFocus(ink(), true);
}

void Ui::drawFocus(int color, bool update) {
    if (focus_ < 0 || focus_ >= static_cast<int>(spots_.size())) return;
    const Spot& s = spots_[focus_];
    const int line = std::max(3, width_ / 250);
    // inside a row above its line, around a button
    const int out = s.button ? 2 * line : 0, side = s.button ? -out : margin_ / 3, top = s.button ? -out : line;
    const int x = s.x + side, y = s.y + top, w = s.w - 2 * side, h = s.h - (s.button ? -2 * out : 2 * line + 2);
    FillArea(x, y, w, line, color);
    FillArea(x, y + h - line, w, line, color);
    FillArea(x, y, line, h, color);
    FillArea(x + w - line, y, line, h, color);
    if (update) PartialUpdate(x, y, w, h);
}

void Ui::press(int spot) {
    const Spot s = spots_[spot];  // a copy: the action may redraw and so rebuild spots_
    InvertAreaBW(s.x, s.y, s.w, s.h);
    PartialUpdate(s.x, s.y, s.w, s.h);
    s.action();
}

void Ui::tap(int x, int y) {
    if (task_ || !pager_) return;
    drawFocus(paper(), true);
    focus_ = -1;
    keys_ = false;
    if (y < headerH_) {
        if (searchable() && x >= spots_.back().x) return press(static_cast<int>(spots_.size()) - 1);
        if (screen_ != Screen::Main && x < width_ / 3) back();
        return;
    }
    if (screen_ == Screen::Shots || screen_ == Screen::Comments || (pager_->pageCount() > 1 && y >= height_ - footerH_)) {
        if (x < width_ / 3) turn(-1);
        else if (x > width_ * 2 / 3) turn(1);
        return;
    }
    for (size_t i = 0; i < spots_.size(); ++i) {
        const Spot& s = spots_[i];
        if (x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) return press(static_cast<int>(i));
    }
}

// --- installing -----------------------------------------------------------------------------

void Ui::install(const App& chosen) {
    const App app = chosen;
    startInstall(app, [this, app](bool ok, const std::string& err) {
        if (ok && app.id == MARKET_ID) return restart(app.version);
        draw();
        if (!ok) error(err);
        else info(ICON_INFORMATION, Tf("installed_ok", pick(app.name, lang_).c_str()) +
                                                              (waiting_.count(app.id) ? "\n\n" + std::string(T("restart_hint")) : ""));
    });
}

void Ui::updateAll(std::vector<std::string> ids, int done) {
    if (ids.empty()) {
        startPage_ = 0;
        open(Screen::Main);
        return info(ICON_INFORMATION, Tf("updated_all", done));
    }
    const App* app = catalog_.find(ids.front());
    ids.erase(ids.begin());
    if (!app) return updateAll(ids, done);
    const std::string market = app->id == MARKET_ID ? app->version : "";
    startInstall(*app, [this, ids, done, market](bool ok, const std::string& err) {
        if (ok && !market.empty()) return restart(market);  // it is the last one
        if (ok) return updateAll(ids, done + 1);
        draw();
        error(err);
    });
}

// --- the list for another reader ------------------------------------------------------------

namespace {
// Folder of the memory card, "" when there is none: the mount point is then a part of the system.
std::string cardRoot() {
    struct stat card, parent;
    return stat(MK_CARD, &card) == 0 && stat((std::string(MK_CARD) + "/..").c_str(), &parent) == 0 && card.st_dev != parent.st_dev ? MK_CARD : "";
}
}  // namespace

std::string Ui::appList() const {
    std::string out, text;
    const std::string card = cardRoot();
    if (readFile(ROOT + APP_LIST, text)) out = text + "\n";
    if (!card.empty() && readFile(card + APP_LIST, text)) out += text;
    return out;
}

bool Ui::storeAppList(const std::string& text) const {
    const std::string card = cardRoot();
    const bool onCard = !card.empty() && writeFileAtomic(card + APP_LIST, text);
    return writeFileAtomic(ROOT + APP_LIST, text) || onCard;
}

void Ui::saveApps() {
    std::vector<std::string> ids;
    for (const App* a : filtered(Filter::Installed, ""))
        if (a->id != MARKET_ID) ids.push_back(a->id);
    draw();
    if (ids.empty()) return info(ICON_INFORMATION, T("save_apps_empty"));
    // those of the old list that are not here yet would be lost
    const std::vector<std::string> missing = missingApps();
    auto store = [this, ids] {
        const bool ok = storeAppList(writeAppList(ids, catalog_, lang_));
        appLog("list of %d apps: %s", static_cast<int>(ids.size()), ok ? "ok" : "failed");
        draw();
        if (!ok) return error("write: list");
        info(ICON_INFORMATION, Tf("saved_apps", static_cast<int>(ids.size()), APP_LIST + 1));
    };
    if (missing.empty()) return store();
    dialog(ICON_QUESTION, Tf("save_apps_ask", static_cast<int>(missing.size())), T("save"), T("cancel"), nullptr, [this, store](int b) {
        if (b == 1) store();
        else draw();
    });
}

std::vector<std::string> Ui::missingApps() const {
    std::vector<std::string> out;
    for (const std::string& id : readAppList(appList())) {
        const App* a = catalog_.find(id);
        if (a && id != MARKET_ID && compatibility(*a, device_).build && stateOf(*a) == State::None) out.push_back(id);
    }
    return out;
}

void Ui::askInstallApps() {
    const std::vector<std::string> ids = missingApps();
    draw();
    if (ids.empty()) return;
    std::string names;
    for (const std::string& id : ids) names += (names.empty() ? "" : ", ") + pick(catalog_.find(id)->name, lang_);
    dialog(ICON_QUESTION, Tf("install_apps_ask", names.c_str()), T("install"), T("cancel"), nullptr, [this, ids](int b) {
        if (b == 1) installApps(ids, 0, {});
        else draw();
    });
}

bool Ui::offerApps() {
    std::string done;
    for (const auto& r : installer_.installed())
        if (r.first != MARKET_ID) return false;
    if (readFile(OFFERED_PATH, done) || missingApps().empty()) return false;
    if (!(makeDirs(CONFIG), writeFileAtomic(OFFERED_PATH, "1"))) return false;
    askInstallApps();
    return true;
}

void Ui::installApps(std::vector<std::string> ids, int done, std::vector<std::string> failed) {
    if (ids.empty()) {
        startPage_ = 0;
        open(Screen::Main);
        std::string text = Tf("apps_installed", done), names;
        for (const std::string& name : failed) names += (names.empty() ? "" : ", ") + name;
        if (!names.empty()) text += "\n" + Tf("apps_failed", names.c_str());
        if (!waiting_.empty()) text += "\n\n" + std::string(T("restart_hint"));
        return info(ICON_INFORMATION, text);
    }
    const App* app = catalog_.find(ids.front());
    ids.erase(ids.begin());
    if (!app) return installApps(ids, done, failed);
    const std::string name = pick(app->name, lang_);
    startInstall(*app, [this, ids, done, failed, name](bool ok, const std::string& err) {
        std::vector<std::string> bad = failed;
        if (!ok) bad.push_back(name);
        if (err == "cancelled") return installApps({}, done, bad);
        installApps(ids, done + ok, bad);
    });
}

// Starts the application and closes the market. NewTask is looked up at run time, as in Knihovníček.
bool Ui::startTask(const std::string& path, const std::string& id, const std::string& name) {
    using NewTaskFn = int (*)(const char*, const char* const[], const char*, const char*, const ibitmap*, unsigned int);
    auto newTask = reinterpret_cast<NewTaskFn>(dlsym(RTLD_DEFAULT, "NewTask"));
    const char* const args[] = {path.c_str(), nullptr};
    const int rc = newTask ? newTask(path.c_str(), args, id.c_str(), name.c_str(), nullptr, TASK_MAKEACTIVE) : -1;
    appLog("start %s: rc=%d", path.c_str(), rc);
    return rc >= 0;
}

// The new version tells about the update when it starts; without NewTask the user opens it again.
void Ui::restart(const std::string& version) {
    writeFileAtomic(UPDATED_PATH, version);
    startTask(ROOT + "/applications/" + MARKET_ID + ".app", MARKET_ID, T("title"));
    CloseApp();
}

void Ui::launch(const App& app) {
    const std::string path = ROOT + "/" + (app.menu.empty() ? app.main : app.menu[0].path);
    const std::string name = pick(app.name, lang_);
    if (startTask(path, app.id, name)) return CloseApp();
    draw();
    info(ICON_ERROR, Tf("launch_failed", name.c_str()));
}

void Ui::startInstall(const App& chosen, std::function<void(bool, const std::string&)> finish) {
    const App app = chosen;
    const Compatibility c = compatibility(app, device_);
    if (!c.build) return draw();
    const Build build = *c.build;
    const long long needed = build.size * 5 + 5 * 1024 * 1024;  // the download, its content and the old version
    auto full = [needed] {
        const long long space = freeSpace();
        return space >= 0 && space < needed;
    };
    if (full()) installer_.forgetPrevious();
    if (full()) {
        draw();
        return error("no space");
    }
    if (!online()) return;
    const std::string name = pick(app.name, lang_);
    run(Tf("downloading", name.c_str()), [this, app, build, name](Task& t, std::string& err) {
        const std::string path = CONFIG + "/download";
        Http http;
        http.setCancel(&t.cancel);
        http.setProgress(&t.now, &t.total);
        std::string data;
        const bool fetched = http.fetchFile(build.url, path, 1800, err);
        if (fetched && !readFile(path, data)) err = "write: download";
        removeFile(path);
        if (!fetched || data.empty()) return false;
        if (t.cancel.load()) return false;
        t.setText(Tf("installing", name.c_str()));
        return installer_.install(app, build, data, err);
    }, [this, app, finish](bool ok, const std::string& err) {
        if (ok && app.id != MARKET_ID) {
            writeIcons(app);
            bool changed = false;
            changeMenu([&](const std::string& in, std::string& out) {
                return changed = addMenuEntries(in, menuWithIcons(app), lang_, out);
            });
            if (changed) setWaiting(app.id, true);
            const std::string list = appList();  // once saved, it follows what is installed
            if (!list.empty()) storeAppList(changeAppList(list, app.id, true, catalog_, lang_));
        }
        finish(ok, err);
    });
}

void Ui::askRemove(const App& chosen) {
    const App app = chosen;
    draw();
    const std::string name = pick(app.name, lang_);
    if (app.data.empty()) {
        dialog(ICON_QUESTION, Tf("remove_ask", name.c_str()), T("remove"), T("cancel"), nullptr, [this, app](int b) {
            if (b == 1) remove(app, false);
        });
        return;
    }
    dialog(ICON_QUESTION, Tf("remove_data_ask", name.c_str()), T("keep_data"), T("delete_data"), T("cancel"),
           [this, app](int b) {
               if (b == 1 || b == 2) remove(app, b == 2);
           });
}

void Ui::remove(const App& app, bool withData) {
    auto it = installer_.installed().find(app.id);
    if (it == installer_.installed().end()) return;
    const std::vector<std::string> menu = it->second.menu;
    std::string err;
    const bool ok = installer_.remove(app.id, withData, err);
    appLog("remove %s (settings: %d): %s", app.id.c_str(), withData, ok ? "ok" : err.c_str());
    if (ok) {
        changeMenu([&](const std::string& in, std::string& out) { return removeMenuEntries(in, menu, out); });
        for (bool focused : {false, true}) removeFile(ROOT + "/" + iconFileOf(app.id, focused));
        setWaiting(app.id, false);
        const std::string list = appList();
        if (!list.empty()) storeAppList(changeAppList(list, app.id, false, catalog_, lang_));
    }
    draw();
    if (!ok) error(err);
    else info(ICON_INFORMATION, Tf("removed_ok", pick(app.name, lang_).c_str()));
}

void Ui::askGoBack(const App& chosen) {
    const App app = chosen;
    const std::string version = installer_.previous(app.id), name = pick(app.name, lang_);
    draw();
    dialog(ICON_QUESTION, Tf("go_back_ask", name.c_str(), version.c_str()), T("go_back_yes"), T("cancel"), nullptr,
           [this, app, version, name](int b) {
        if (b != 1) return;
        std::string err;
        const bool ok = installer_.restore(app, err);
        appLog("back to %s %s: %s", app.id.c_str(), version.c_str(), ok ? "ok" : err.c_str());
        draw();
        if (!ok) return error(err);
        info(ICON_INFORMATION, Tf("went_back", name.c_str(), version.c_str()));
    });
}

// --- background task ------------------------------------------------------------------------

void Ui::run(const std::string& text, std::function<bool(Task&, std::string&)> work,
             std::function<void(bool, const std::string&)> finish) {
    task_.reset(new Task());
    task_->text = text;
    finish_ = std::move(finish);
    taskStart_ = std::time(nullptr);
    progressText_ = text;
    progressPercent_ = 0;
    appLog("task: %s", text.c_str());
    OpenProgressbar(ICON_INFORMATION, T("title"), text.c_str(), 0, progressTrampoline);
    Task* t = task_.get();
    thread_ = std::thread([t, work] {
        std::string err;
        const bool ok = work(*t, err);
        if (!ok && t->cancel.load()) err = "cancelled";
        t->ok = ok;
        t->err = err;
        t->done = true;
    });
    SetHardTimer("mk_task", taskTimer, 300);
}

void Ui::cancelTask() {
    if (task_) task_->cancel = true;
}

void Ui::pollTask() {
    if (!task_) return;
    if (!task_->done.load()) {
        std::string text;
        {
            std::lock_guard<std::mutex> lock(task_->mutex);
            text = task_->text;
        }
        if (task_->cancel.load()) text = T("cancelling");
        const int elapsed = static_cast<int>(std::time(nullptr) - taskStart_);
        const int percent = busyPercent(task_->now.load(), task_->total.load(), elapsed);
        if (text != progressText_ || percent != progressPercent_) {
            progressText_ = text;
            progressPercent_ = percent;
            UpdateProgressbar(text.c_str(), percent);
        }
        SetHardTimer("mk_task", taskTimer, 300);
        return;
    }
    thread_.join();
    CloseProgressbar();
    const bool ok = task_->ok;
    const std::string err = task_->err;
    task_.reset();
    auto finish = std::move(finish_);
    finish_ = nullptr;
    appLog("task done: %s %s", ok ? "ok" : "failed", err.c_str());
    if (finish) finish(ok, err);
}

void Ui::drawConnecting() {
    clearPage();
    SetFont(rowFont, ink());
    DrawTextRect(margin_, 0, width_ - 2 * margin_, height_, T("connecting"), ALIGN_CENTER | VALIGN_MIDDLE);
    FullUpdate();
}

bool Ui::online() {
    drawConnecting();
    const int rc = NetConnect(nullptr);
    appLog("NetConnect rc=%d", rc);
    draw();
    if (rc == NET_OK) return true;
    info(ICON_ERROR, T("no_network"));
    return false;
}

void Ui::error(const std::string& err) {
    if (err == "cancelled") return;
    appLog("error: %s", err.c_str());
    info(ICON_ERROR, errorText(err, catalog_, lang_));
}

// --- the market in the reader ---------------------------------------------------------------

void Ui::writeIcons(const App& app) {
    const std::string pixels = decodeIcon(app.icon);
    if (pixels.empty()) return;
    for (bool focused : {false, true}) {
        const std::string path = ROOT + "/" + iconFileOf(app.id, focused), wanted = iconBmp(pixels, focused);
        std::string current;
        if (readFile(path, current) && current == wanted) continue;
        makeDirs(ROOT + "/applications/icons");
        if (!writeFileAtomic(path, wanted)) appLog("cannot write %s", path.c_str());
    }
}

void Ui::loadWaiting() {
    std::string boot, saved, id;
    if (!readFile(BOOT_ID, boot) || !readFile(WAITING, saved)) return;
    if (!startsWith(saved, boot)) {  // restarted since then
        removeFile(WAITING);
        return;
    }
    std::istringstream lines(saved.substr(boot.size()));
    while (lines >> id) waiting_.insert(id);
}

void Ui::setWaiting(const std::string& id, bool waiting) {
    if (waiting) waiting_.insert(id);
    else waiting_.erase(id);
    std::string text;
    if (!readFile(BOOT_ID, text)) return;
    for (const std::string& w : waiting_) text += w + "\n";
    makeDirs(CONFIG);
    if (!writeFileAtomic(WAITING, text)) appLog("cannot write %s", WAITING.c_str());
}

bool Ui::refreshMenu(bool all) {
    std::vector<MenuItem> items;
    for (const auto& r : installer_.installed()) {
        const App* app = catalog_.find(r.first);
        if (!app || app->id == MARKET_ID) continue;
        bool needed = false;
        for (const MenuItem& m : app->menu) needed = needed || m.icon.empty();
        if (needed) writeIcons(*app);
        for (const MenuItem& m : menuWithIcons(*app)) items.push_back(m);
    }
    // Every entry is moved once: versions before 0.5.2 put all of them in "@General". The file has a line "id group"
    // for each, so that one the user moves back stays there.
    const std::string file = CONFIG + "/groups";
    std::string saved, now;
    bool moved = false;
    readFile(file, saved);
    std::map<std::string, std::string> before;
    std::istringstream lines(saved);
    for (std::string id, group; lines >> id >> group;) before[id] = group;
    for (MenuItem& m : items) {
        const auto was = before.find(m.id);
        m.moveFrom = was == before.end() ? "@General" : was->second;
        now += m.id + " " + m.group + "\n";
    }
    const bool ok = changeMenu([&](const std::string& in, std::string& out) {
        if (!(all ? addMenuEntries : refreshMenuEntries)(in, items, lang_, out)) return false;
        for (const MenuItem& m : items) moved = moved || groupOf(in, m.id) != groupOf(out, m.id);
        return true;
    });
    if (ok && now != saved && !(makeDirs(CONFIG), writeFileAtomic(file, now))) appLog("cannot write %s", file.c_str());
    return ok && moved;
}

void Ui::prepareFiles() {
    makeDirs(PROGRAM_DIR);
    const std::pair<const char*, std::string> files[] = {
        {"cacert.pem", caCertificates()}, {"icon.bmp", iconFile()}, {"icon_f.bmp", focusedIconFile()}};
    for (const auto& f : files) {
        const std::string path = PROGRAM_DIR + "/" + f.first;
        std::string current;
        if (readFile(path, current) && current == f.second) continue;
        if (!writeFileAtomic(path, f.second)) appLog("cannot write %s", path.c_str());
    }
    MenuItem me;
    me.id = std::string("U_") + MARKET_ID;
    me.path = std::string("applications/") + MARKET_ID + ".app";
    me.title["en"] = T("title");
    me.icon = std::string("applications/") + MARKET_ID + "/icon.bmp";
    me.iconFocused = std::string("applications/") + MARKET_ID + "/icon_f.bmp";
    changeMenu([&](const std::string& in, std::string& out) { return addMenuEntries(in, {me}, lang_, out); });
}

// view.json as it was before the first change stays as view.json.market.bak.
bool Ui::changeMenu(const std::function<bool(const std::string&, std::string&)>& change,
                    const std::vector<std::string>& retired) {
    const std::string path = ROOT + "/" + VIEW_JSON, backup = path + "." + MARKET_ID + ".bak";
    std::string text, out;
    if (!readFile(path, text)) {
        appLog("menu: cannot read %s", path.c_str());
        return false;
    }
    bool changed = change(text, out);
    if (!groupsPaused_ && (own_.on || !retired.empty())) {
        std::map<std::string, std::string> home;
        for (const auto& r : installer_.installed()) {
            for (const std::string& id : r.second.menu) home[id] = "@General";
            if (const App* app = catalog_.find(r.first))
                for (const MenuItem& m : app->menu)
                    if (home.count(m.id) && !m.group.empty()) home[m.id] = m.group;
        }
        home.erase(std::string("U_") + MARKET_ID);  // always where the user can find it
        std::string arranged;
        if (arrangeOwnGroups(changed ? out : text, wantedGroups(), retired, home, arranged)) {
            out = arranged;
            changed = true;
        }
    }
    if (!changed) return true;
    if (!fileExistsOnDisk(backup) && !writeFileAtomic(backup, text)) {
        appLog("menu: no backup, not changed");
        return false;
    }
    const bool ok = writeFileAtomic(path, out);
    appLog("menu: %s", ok ? "changed" : "write failed");
    return ok;
}

std::vector<OwnGroup> Ui::wantedGroups() const {
    std::vector<OwnGroup> out;
    if (!own_.on) return out;
    for (const OwnGroup& g : own_.groups) {
        out.push_back({g.title, {}});
        for (const std::string& id : g.apps) {
            const auto it = installer_.installed().find(id);
            if (it == installer_.installed().end() || id == MARKET_ID) continue;
            out.back().apps.insert(out.back().apps.end(), it->second.menu.begin(), it->second.menu.end());
        }
    }
    return out;
}

void Ui::setOwnGroups(const OwnGroups& own, const std::vector<std::string>& retired) {
    const OwnGroups before = own_;
    std::string menu, now;
    readFile(ROOT + "/" + VIEW_JSON, menu);
    own_ = own;
    makeDirs(CONFIG);
    bool ok = writeFileAtomic(GROUPS_PATH, printOwnGroups(own_));
    if (ok && !changeMenu([](const std::string&, std::string&) { return false; }, retired)) {
        ok = false;
        writeFileAtomic(GROUPS_PATH, printOwnGroups(before));
    }
    if (!ok) own_ = before;
    else if (readFile(ROOT + "/" + VIEW_JSON, now) && now != menu) groupsChanged_ = true;
    draw();
    if (!ok) error("write: menu_groups");
}

void Ui::askGroupTitle(const std::string& old) {
    std::snprintf(typed, sizeof typed, "%s", old.c_str());
    typing_ = true;
    typedDone = [this, old](const std::string& title) {
        typing_ = false;
        if (title.empty() || title == old) return draw();
        bool ok = ownGroupTitleOk(title);
        for (const OwnGroup& g : own_.groups) ok = ok && g.title != title;
        if (!ok) {
            draw();
            return info(ICON_INFORMATION, T("group_bad_name"));
        }
        OwnGroups own = own_;
        group_ = title;
        if (old.empty()) {
            own.groups.push_back({title, {}});
            // one that is in the menu already, made by hand: with what the market has installed there
            std::string view;
            readFile(ROOT + "/" + VIEW_JSON, view);
            for (const std::string& entry : entriesOf(view, title))
                for (const auto& r : installer_.installed())
                    if (r.first != MARKET_ID && std::count(r.second.menu.begin(), r.second.menu.end(), entry) &&
                        !std::count(own.groups.back().apps.begin(), own.groups.back().apps.end(), r.first))
                        own.groups.back().apps.push_back(r.first);
        }
        for (OwnGroup& g : own.groups)
            if (g.title == old) g.title = title;
        screen_ = Screen::Group;
        pager_.reset();
        setOwnGroups(own, old.empty() ? std::vector<std::string>() : std::vector<std::string>{old});
    };
    OpenKeyboard(T(old.empty() ? "group_new" : "group_rename"), typed, 30, KBD_NORMAL, typedTrampoline);
}

bool Ui::askRestoreGroups() {
    std::string view;
    if (!own_.on || own_.groups.empty() || !readFile(ROOT + "/" + VIEW_JSON, view) || !ownGroupsSupported(view)) return false;
    dialog(ICON_QUESTION, T("groups_restore"), T("groups_restore_yes"), T("groups_restore_no"), nullptr, [this](int b) {
        groupsPaused_ = false;
        OwnGroups own = own_;
        own.on = b == 1;
        setOwnGroups(own, {});
        groupsChanged_ = false;
    });
    return true;
}

void Ui::buildGroupRows() {
    std::string view;
    if (!readFile(ROOT + "/" + VIEW_JSON, view) || !ownGroupsSupported(view)) {
        rows_.push_back({T("groups_unavailable"), "", Icon::None, nullptr, ""});
        return;
    }
    if (screen_ == Screen::Groups) {
        rows_.push_back({T("own_groups"), T("own_groups_sub"), Icon::Folder, [this] {
            OwnGroups own = own_;
            own.on = !own.on;
            std::vector<std::string> retired;
            for (const OwnGroup& g : own.groups) retired.push_back(g.title);
            setOwnGroups(own, own.on ? std::vector<std::string>() : retired);
        }, "", own_.on});
        if (!own_.on) return;
        for (const OwnGroup& g : own_.groups) {
            int count = 0;
            for (const std::string& id : g.apps) count += static_cast<int>(installer_.installed().count(id));
            const std::string title = g.title;
            rows_.push_back({title, "", Icon::Apps, [this, title] {
                group_ = title;
                open(Screen::Group);
            }, "", -1, "", count});
        }
        rows_.push_back({T("group_new"), T("group_new_sub"), Icon::Plus, [this] { askGroupTitle(""); }, ""});
        return;
    }
    std::vector<std::pair<std::string, std::string>> apps;  // name, id
    for (const auto& r : installer_.installed()) {
        if (r.first == MARKET_ID || r.second.menu.empty()) continue;
        const App* app = catalog_.find(r.first);
        apps.emplace_back(app ? pick(app->name, lang_) : r.first, r.first);
    }
    std::sort(apps.begin(), apps.end(), [](const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b) {
        return toLower(a.first) < toLower(b.first);
    });
    for (const auto& a : apps) {
        std::string in;
        for (const OwnGroup& g : own_.groups)
            if (std::count(g.apps.begin(), g.apps.end(), a.second)) in = g.title;
        const std::string id = a.second;
        const bool here = in == group_;
        rows_.push_back({a.first, here ? "" : in, Icon::None, [this, id, here] {
            OwnGroups own = own_;
            for (OwnGroup& g : own.groups) {
                g.apps.erase(std::remove(g.apps.begin(), g.apps.end(), id), g.apps.end());
                if (!here && g.title == group_) g.apps.push_back(id);
            }
            setOwnGroups(own, {});
        }, "", here});
    }
    if (apps.empty()) rows_.push_back({T("empty"), "", Icon::None, nullptr, ""});
    rows_.push_back({T("group_rename"), "", Icon::Reviews, [this] { askGroupTitle(group_); }, ""});
    rows_.push_back({T("group_delete"), T("group_delete_sub"), Icon::Trash, [this] {
        OwnGroups own = own_;
        for (size_t i = own.groups.size(); i-- > 0;)
            if (own.groups[i].title == group_) own.groups.erase(own.groups.begin() + i);
        screen_ = Screen::Groups;
        pager_.reset();
        setOwnGroups(own, {group_});
    }, ""});
}

}  // namespace mk
