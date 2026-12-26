#include "app.h"

#include <dlfcn.h>
#include <inkview.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <map>
#include <sstream>

#include "appicon.h"
#include "brand.h"
#include "desktop.h"
#include "embedded.h"
#include "fsutil.h"
#include "http.h"
#include "i18n.h"
#include "sha256.h"
#include "signature.h"
#include "util.h"

namespace mk {

namespace {

#ifndef MK_STORAGE  // the simulator on a PC uses another folder
#define MK_STORAGE "/mnt/ext1"
#endif
const std::string ROOT = MK_STORAGE;
const std::string PROGRAM_DIR = ROOT + "/applications/" + MARKET_ID;
const std::string CONFIG = PROGRAM_DIR + "/data";
const std::string WAITING = CONFIG + "/restart.txt";  // the boot and the applications installed since then
const char* const BOOT_ID = "/proc/sys/kernel/random/boot_id";
const std::string LOG_PATH = CONFIG + "/log.txt";
const std::string CATALOG_PATH = CONFIG + "/catalog.json";
const std::string UPDATED_PATH = CONFIG + "/updated";  // the version the market has just been updated to
const std::string OWN_PATH = CONFIG + "/own.json";
const std::string CHECKED_PATH = CONFIG + "/checked";  // time of the last quiet check
const std::string AUTO_PATH = CONFIG + "/auto_refresh";  // "0": the catalogue is refreshed only by hand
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
ifont *titleFont = nullptr, *rowFont = nullptr, *subFont = nullptr;
std::function<void()> laterFn;
std::function<void(int)> dialogDone;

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

void dialog(int icon, const std::string& text, const char* b1, const char* b2, const char* b3,
            std::function<void(int)> done) {
    dialogDone = std::move(done);
    if (b3) Dialog3(icon, T("title"), text.c_str(), b1, b2, b3, dialogTrampoline);
    else Dialog(icon, T("title"), text.c_str(), b1, b2, dialogTrampoline);
}
void info(int icon, const std::string& text) { dialog(icon, text, T("close"), nullptr, nullptr, [](int) {}); }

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
            installer_.load();
            loadWaiting();
            loadCatalog();
            break;
        }
        case EVT_SHOW:
            if (!task_) installer_.lookAgain();
            draw();
            if (!started_) {
                started_ = true;
                prepareFiles();
                const bool moved = refreshMenu();
                std::string version;
                const bool updated = readFile(UPDATED_PATH, version);
                if (updated) removeFile(UPDATED_PATH);
                if (updated && version == MK_VERSION) info(ICON_INFORMATION, Tf("market_updated", MK_VERSION));
                else if (moved) info(ICON_INFORMATION, T("menu_changed"));
                checkQuietly();
            }
            break;
        case EVT_POINTERUP:
            tap(par1, par2);
            break;
        case EVT_KEYPRESS:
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
    err.clear();
    return true;
}

void Ui::refreshCatalog(std::function<void()> finish) {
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
    }, [this, fresh, finish](bool ok, const std::string& err) {
        if (ok) {
            catalog_ = *fresh;
            refreshMenu();
        }
        draw();
        if (!ok) return error(err);
        if (finish) return finish();
        const int updates = static_cast<int>(filtered(Filter::Updates, "").size());
        info(ICON_INFORMATION, updates ? Tf("refreshed_updates", updates) : std::string(T("refreshed")));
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
    if (!quiet_->done.load() || task_ || dialogDone || laterFn || screen_ != Screen::Main) {
        SetHardTimer("mk_quiet", quietTrampoline, 1000);
        return;
    }
    quietThread_.join();
    appLog("quiet check: %s", quiet_->ok ? "ok" : quiet_->err.c_str());
    const bool newer = quiet_->ok && (quiet_->catalog.serial > catalog_.serial || quiet_->catalog.ownSerial > catalog_.ownSerial);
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
    for (const App& a : catalog_.apps) {
        const Compatibility c = compatibility(a, device_);
        // the state reads the whole program from the storage: only where it matters
        const bool matters = f == Filter::Updates || f == Filter::Installed || c.fit == Fit::No;
        const State s = matters ? stateOf(a) : State::None;
        const bool fits = offered(s, c);
        if ((f == Filter::All && fits) || (f == Filter::Category && fits && a.category == category) ||
            (f == Filter::Unsuitable && !fits) || (f == Filter::Updates && s == State::Update && c.build) ||
            (f == Filter::Installed && s != State::None))
            out.push_back(&a);
    }
    std::stable_sort(out.begin(), out.end(), [this](const App* a, const App* b) {
        return toLower(pick(a->name, lang_)) < toLower(pick(b->name, lang_));
    });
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
    } else if (screen_ == Screen::Settings || screen_ == Screen::About ||
               (screen_ == Screen::List && filter_ == Filter::Unsuitable)) {
        open(Screen::More);
    } else if (screen_ == Screen::Feedback) {
        open(feedbackId_ == MARKET_ID ? Screen::About : Screen::Detail);
    } else {
        open(Screen::Main);
    }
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
        rows_.push_back({T("refresh"), Tf("refresh_sub", catalogName(catalog_).c_str()), Icon::Download, [this] { refreshCatalog(); }, ""});
        const bool on = autoRefresh();
        rows_.push_back({T("auto_refresh"), T("auto_refresh_sub"), Icon::Update, [this, on] { setAutoRefresh(!on); }, "", on});
    } else if (screen_ == Screen::Feedback) {
        auto form = [this](const char* title, Icon icon, Feedback kind, const char* text) {
            rows_.push_back({T(title), T("feedback_tap"), icon, [this, kind, text] {
                const App* a = catalog_.find(feedbackId_);
                const std::string version = feedbackId_ == MARKET_ID                 ? MK_VERSION
                                            : a ? installer_.version(*a) : "";
                const char* model = GetDeviceModel();
                const char* firmware = GetSoftwareVersion();
                showAddress(T(text), feedbackUrl(kind, a ? pick(a->name, "en") : feedbackId_, version,
                                                 model ? model : "", firmware ? firmware : ""));
            }, ""});
        };
        form("works_question", Icon::Check, Feedback::Works, "works_text");
        form("report_bug", Icon::Mail, Feedback::Bug, "bug_text");
        if (feedbackId_ == MARKET_ID) form("suggest_idea", Icon::Plus, Feedback::Idea, "idea_text");
    } else if (screen_ == Screen::List) {
        const std::vector<const App*> apps = filtered(filter_, category_);
        if (filter_ == Filter::Updates && apps.size() > 1) {
            std::vector<std::string> ids;
            for (const App* a : apps)
                if (a->id != MARKET_ID) ids.push_back(a->id);
            for (const App* a : apps)
                if (a->id == MARKET_ID) ids.push_back(a->id);  // itself the last
            rows_.push_back({T("update_all"), Tf("count", static_cast<int>(ids.size())), Icon::Update,
                             [this, ids] { updateAll(ids, 0); }, ""});
        }
        if (filter_ == Filter::Category && category_ == "games")
            rows_.push_back({T("web_games"), T("web_games_sub"), Icon::Web, [this] { open(Screen::Web); }, ""});
        for (const App* a : apps) {
            const State s = stateOf(*a);
            const Compatibility c = compatibility(*a, device_);
            const Icon icon = !offered(s, c) ? Icon::Info : s == State::Update ? Icon::Update : s != State::None ? Icon::Check : Icon::Download;
            const std::string id = a->id;
            rows_.push_back({pick(a->name, lang_), rowText(*a, s, c, lang_), icon, [this, id] {
                listPage_ = pager_ ? pager_->page() : 0;
                appId_ = id;
                open(Screen::Detail);
            }, a->icon, -1, id});
        }
        listIds_.clear();
        for (const App* a : apps) listIds_.push_back(a->id);
        if (rows_.empty()) rows_.push_back({T("empty"), "", Icon::None, nullptr, ""});
    }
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

    ClearScreen();
    drawHeader();
    if (screen_ == Screen::Detail) drawDetail();
    if (screen_ == Screen::About) drawAbout();
    if (screen_ == Screen::Shots) drawShot();
    if (screen_ == Screen::Address) drawAddress();
    spots_.clear();
    for (int i = pager_->first(); i < std::min(count, pager_->first() + pager_->perPage()); ++i) {
        drawRow(i);
        if (rows_[i].action) spots_.push_back({0, headerH_ + (i - pager_->first()) * rowH_, width_, rowH_, rows_[i].action, false});
    }
    if (screen_ == Screen::Main) drawBar();
    for (const Button& b : buttons_) spots_.push_back({b.x, b.y, b.w, b.h, b.action, true});
    std::stable_sort(spots_.begin(), spots_.end(),
                     [](const Spot& a, const Spot& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    focus_ = std::min(focus_, static_cast<int>(spots_.size()) - 1);
    drawFocus(BLACK, false);
    if (pager_->pageCount() > 1) drawFooter(pager_->page(), pager_->pageCount());
    DrawPanel(nullptr, "", nullptr, -1);
    FullUpdate();
}

void Ui::drawFooter(int page, int count) {
    const int fy = height_ - footerH_, s = footerH_ / 2;
    FillArea(0, fy, width_, 2, BLACK);
    drawIcon(Icon::Back, margin_, fy + (footerH_ - s) / 2, s, BLACK);
    drawIcon(Icon::Next, width_ - margin_ - s, fy + (footerH_ - s) / 2, s, BLACK);
    const std::string text = std::to_string(page + 1) + " / " + std::to_string(count);
    SetFont(rowFont, BLACK);
    DrawTextRect(0, fy, width_, footerH_, text.c_str(), ALIGN_CENTER | VALIGN_MIDDLE);
}

void Ui::drawBar() {
    const int y = height_ - footerH_, half = width_ / 2, s = footerH_ * 9 / 20, gap = margin_ / 2;
    FillArea(0, y, width_, 2, BLACK);
    FillArea(half, y + footerH_ / 5, 2, footerH_ * 3 / 5, LGRAY);
    auto part = [&](int x, Icon icon, const char* key, std::function<void()> action) {
        SetFont(rowFont, BLACK);
        const std::string text = T(key);
        const int w = std::min(StringWidth(text.c_str()) + 2, half - s - gap - margin_), left = x + (half - s - gap - w) / 2;
        drawIcon(icon, left, y + (footerH_ - s) / 2, s, BLACK);
        DrawTextRect(left + s + gap, y, w, footerH_, text.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
        spots_.push_back({x, y + 2, half, footerH_ - 2, std::move(action), false});
    };
    part(0, Icon::More, "more", [this] { open(Screen::More); });
    part(half, Icon::Exit, "exit_app", [] { CloseApp(); });
}

void Ui::drawHeader() {
    const bool adding = screen_ == Screen::Address && addressFrom_ == Screen::More;
    const bool web = screen_ == Screen::Web || (screen_ == Screen::Address && addressFrom_ == Screen::Web);
    const bool feedback = screen_ == Screen::Feedback || screen_ == Screen::Address;
    const App* app = screen_ == Screen::Shots ? catalog_.find(appId_) : nullptr;
    const std::string title = screen_ == Screen::Main     ? T("title")
                              : screen_ == Screen::More   ? T("more")
                              : screen_ == Screen::About  ? T("about")
                              : screen_ == Screen::Settings ? T("settings")
                              : screen_ == Screen::Detail ? T("detail")
                              : web                       ? T("web_games")
                              : adding                    ? T("add_app")
                              : feedback                  ? T("feedback")
                              : app                       ? pick(app->name, lang_)
                              : filter_ == Filter::All    ? T("all_apps")
                              : filter_ == Filter::Updates   ? T("updates")
                              : filter_ == Filter::Installed ? T("installed_apps")
                              : filter_ == Filter::Unsuitable ? T("unsuitable")
                                                             : categoryName(category_);
    const int s = headerH_ / 2, iy = (headerH_ - s) / 2;
    SetFont(titleFont, BLACK);
    if (screen_ == Screen::Main) {  // the icon and the name together in the middle
        const int gap = margin_ / 2, room = width_ - 2 * margin_ - s - gap;
        const int w = std::min(StringWidth(title.c_str()) + 2, room), x = (width_ - s - gap - w) / 2;
        drawIcon(Icon::App, x, iy, s, BLACK);
        DrawTextRect(x + s + gap, 0, w, headerH_, title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    } else {
        const int x = margin_ * 2 + s;
        drawIcon(Icon::Back, margin_, iy, s, BLACK);
        DrawTextRect(x, 0, width_ - x - margin_, headerH_, title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    }
    FillArea(0, headerH_ - 3, width_, 3, BLACK);
}

void Ui::drawRow(int index) {
    const Row& row = rows_[index];
    const int y = headerH_ + (index - pager_->first()) * rowH_, s = rowH_ * 9 / 20;
    const int big = rowH_ * 3 / 5, small = rowH_ / 3;
    const bool own = drawAppIcon(row.appIcon, margin_, y + (rowH_ - big) / 2, big);
    if (own) drawIcon(row.icon, width_ - margin_ - small, y + (rowH_ - small) / 2, small, BLACK);
    else drawIcon(row.icon, margin_, y + (rowH_ - s) / 2, s, BLACK);
    const int x = own ? margin_ * 3 / 2 + big : row.icon == Icon::None ? margin_ : margin_ * 2 + s;
    const int w = width_ - x - margin_ - (own ? small + margin_ / 2 : row.toggle >= 0 ? rowH_ * 3 / 5 + margin_ : row.count >= 0 ? rowH_ : 0);
    if (row.count >= 0) {
        SetFont(rowFont, DGRAY);
        DrawTextRect(width_ - margin_ - rowH_, y, rowH_, rowH_, std::to_string(row.count).c_str(), ALIGN_RIGHT | VALIGN_MIDDLE);
    }
    if (row.toggle >= 0) {  // a frame with the knob on the right when it is on
        const int th = rowH_ * 3 / 10, tw = th * 2, tx = width_ - margin_ - tw, ty = y + (rowH_ - th) / 2;
        const int gap = th / 6;
        if (row.toggle) FillArea(tx, ty, tw, th, BLACK);
        else for (int i = 0; i < 3; ++i) DrawRect(tx + i, ty + i, tw - 2 * i, th - 2 * i, BLACK);
        FillArea(row.toggle ? tx + tw - th + gap : tx + gap, ty + gap, th - 2 * gap, th - 2 * gap, row.toggle ? WHITE : BLACK);
    }
    SetFont(rowFont, row.action ? BLACK : DGRAY);
    if (row.subtitle.empty()) {
        DrawTextRect(x, y, w, rowH_, row.title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    } else {
        DrawTextRect(x, y + rowH_ / 10, w, rowH_ / 2, row.title.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
        SetFont(subFont, DGRAY);
        DrawTextRect(x, y + rowH_ * 11 / 20, w, rowH_ * 7 / 20, row.subtitle.c_str(), ALIGN_LEFT | VALIGN_MIDDLE | DOTS);
    }
    DrawLine(margin_, y + rowH_ - 1, width_ - margin_, y + rowH_ - 1, LGRAY);
}

void Ui::drawDetail() {
    const App* app = catalog_.find(appId_);
    if (!app) return;
    const State state = stateOf(*app);
    const Compatibility c = compatibility(*app, device_);
    const int bh = height_ / 11, by = height_ - margin_ - bh, gap = margin_ / 2;
    const bool present = state != State::None && app->id != MARKET_ID;
    const bool extra = present || !app->shots.empty();  // the row with the screenshots and the feedback
    const int bottom = extra ? by - bh * 3 / 4 - gap : by;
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
    text(titleFont, BLACK, pick(app->name, lang_), margin_ / 4);
    std::string facts = Tf("version", app->version.c_str());
    if (c.build) facts += " · " + sizeText(c.build->size);
    facts += " · " + app->license;
    text(subFont, DGRAY, facts, 0);
    text(subFont, DGRAY, app->author, margin_ / 2);
    left = margin_;
    w = width_ - 2 * margin_;
    y = std::max(y, headerH_ + margin_ + side + margin_ / 2);
    text(rowFont, BLACK, fitText(c), margin_ / 2);
    FillArea(margin_, y, w, 1, LGRAY);
    y += margin_ / 2;
    if (state == State::Changed) text(subFont, BLACK, Tf("changed_note", app->version.c_str()), margin_ / 2);
    if (state == State::Manual) text(subFont, BLACK, Tf("manual_note", app->version.c_str()), margin_ / 2);
    if (present && waiting_.count(app->id)) text(subFont, BLACK, T("restart_hint"), margin_ / 2);
    const std::string here = app->id == MARKET_ID ? MK_VERSION : installer_.version(*app);
    if (!here.empty() && here != app->version)
        text(subFont, BLACK, Tf("installed_version", here.c_str()), margin_ / 2);
    const std::string description = app->description.empty() ? pick(app->summary, lang_) : pick(app->description, lang_);
    text(rowFont, BLACK, description, margin_);
    if (!app->news.empty()) text(rowFont, BLACK, Tf("news", pick(app->news, lang_).c_str()), margin_);
    text(subFont, DGRAY, app->source, 0);

    const std::string id = app->id;
    // the application is looked up again: the catalogue may be another one by the time of the tap
    auto add = [&](const char* key, bool strong, void (Ui::*action)(const App&)) {
        buttons_.push_back({0, by, 0, bh, T(key), strong, [this, id, action] {
            if (const App* a = catalog_.find(id)) (this->*action)(*a);
        }});
    };
    if (present && installer_.installed().count(id)) add("remove", false, &Ui::askRemove);
    if (c.build && !(id == MARKET_ID && state == State::Installed))
        add(state == State::Update                               ? "update"
            : state == State::None || state == State::Manual ? "install"
                                                               : "reinstall",
            state == State::None || state == State::Update, &Ui::install);
    if (present && app->menu.size() <= 2) add("launch", state != State::Update, &Ui::launch);
    const int n = static_cast<int>(buttons_.size());
    for (int i = 0; i < n; ++i) {
        buttons_[i].w = (width_ - 2 * margin_ - (n - 1) * gap) / n;
        buttons_[i].x = margin_ + i * (buttons_[i].w + gap);
    }
    const bool both = present && !app->shots.empty();
    const int half = both ? (width_ - 2 * margin_ - gap) / 2 : width_ - 2 * margin_;
    if (!app->shots.empty())
        buttons_.push_back({margin_, bottom, half, bh * 3 / 4, Tf("pictures", static_cast<int>(app->shots.size())), false,
                            [this, id] {
            if (const App* a = catalog_.find(id)) showShots(*a);
        }});
    if (present)
        buttons_.push_back({both ? margin_ + half + gap : margin_, bottom, half, bh * 3 / 4, T("works_question"), false,
                            [this, id] { openFeedback(id); }});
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
    SetFont(rowFont, BLACK);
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
            SetFont(subFont, BLACK);
            const int nh = rowH_ * 3 / 2;
            DrawTextRect(margin_, b.y - h * 3 / 4 - nh - margin_, b.w, nh, Tf("news", news.c_str()).c_str(), ALIGN_LEFT | VALIGN_BOTTOM);
        }
    } else {
        b.text = T("check_updates");
        b.action = [this] {
            refreshCatalog([this] {  // a new version has its own button on the screen now
                const App* a = catalog_.find(MARKET_ID);
                if (a && stateOf(*a) == State::Update) return;
                info(ICON_INFORMATION, T("market_newest"));
            });
        };
    }
    buttons_.push_back(b);
    const int fh = h * 3 / 4;
    buttons_.push_back({margin_, b.y - margin_ / 2 - fh, b.w, fh, T("feedback"), false, [this] { openFeedback(MARKET_ID); }});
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
    open(Screen::Feedback);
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
    SetFont(rowFont, BLACK);
    int textH = TextRectHeight(w, addressText_.c_str(), ALIGN_LEFT);
    if (textH > (bottom - top) / 2) {  // the code needs its half
        SetFont(subFont, BLACK);
        textH = std::min(TextRectHeight(w, addressText_.c_str(), ALIGN_LEFT), (bottom - top) / 2);
    }
    DrawTextRect(margin_, top, w, textH, addressText_.c_str(), ALIGN_LEFT);
    const int qrTop = top + textH + gap, room = bottom - hintH - qrTop;
    const int cell = std::max(1, std::min(w * 3 / 4, room) / cells);  // whole pixels: sharp edges
    const int x0 = (width_ - cell * cells) / 2 + cell * QR_QUIET;
    const int y0 = qrTop + (room - cell * cells) / 2 + cell * QR_QUIET;
    for (int y = 0; y < addressQr_.size; ++y)
        for (int x = 0; x < addressQr_.size; ++x)
            if (addressQr_.at(x, y)) FillArea(x0 + x * cell, y0 + y * cell, cell, cell, BLACK);
    SetFont(subFont, DGRAY);
    DrawTextRect(margin_, bottom - hintH, w, hintH, T("address_hint"), ALIGN_CENTER | VALIGN_MIDDLE);
}

void Ui::drawButtons() {
    for (const Button& b : buttons_) {
        if (b.strong) {
            FillArea(b.x, b.y, b.w, b.h, BLACK);
        } else {
            FillArea(b.x, b.y, b.w, b.h, WHITE);
            for (int i = 0; i < 3; ++i) DrawRect(b.x + i, b.y + i, b.w - 2 * i, b.h - 2 * i, BLACK);
        }
        SetFont(rowFont, b.strong ? WHITE : BLACK);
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
        drawFocus(WHITE, true);
        focus_ = static_cast<int>(spots_.size()) - 1;
        return drawFocus(BLACK, true);
    }
    drawFocus(WHITE, true);
    focus_ = next;
    drawFocus(BLACK, true);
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
    drawFocus(WHITE, true);
    focus_ = -1;
    keys_ = false;
    if (y < headerH_) {
        if (screen_ != Screen::Main && x < width_ / 3) back();
        return;
    }
    if (screen_ == Screen::Shots || (pager_->pageCount() > 1 && y >= height_ - footerH_)) {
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
    const long long space = freeSpace();
    if (space >= 0 && space < build.size * 5 + 5 * 1024 * 1024) {  // the download, its content and the old version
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
    }
    draw();
    if (!ok) error(err);
    else info(ICON_INFORMATION, Tf("removed_ok", pick(app.name, lang_).c_str()));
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
    ClearScreen();
    SetFont(rowFont, BLACK);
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

bool Ui::refreshMenu() {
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
    const std::string file = CONFIG + "/groups.txt";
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
        if (!refreshMenuEntries(in, items, lang_, out)) return false;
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
bool Ui::changeMenu(const std::function<bool(const std::string&, std::string&)>& change) {
    const std::string path = ROOT + "/" + VIEW_JSON, backup = path + "." + MARKET_ID + ".bak";
    std::string text, out;
    if (!readFile(path, text)) {
        appLog("menu: cannot read %s", path.c_str());
        return false;
    }
    if (!change(text, out)) return true;
    if (!fileExistsOnDisk(backup) && !writeFileAtomic(backup, text)) {
        appLog("menu: no backup, not changed");
        return false;
    }
    const bool ok = writeFileAtomic(path, out);
    appLog("menu: %s", ok ? "changed" : "write failed");
    return ok;
}

}  // namespace mk
