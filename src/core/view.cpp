#include "view.h"

#include <ctime>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <set>
#include <sstream>
#include "cJSON.h"

#include "i18n.h"
#include "qr.h"
#include "sha256.h"
#include "util.h"

namespace mk {

Pager::Pager(int top, int bottom, int rowHeight, int count)
    : perPage_(std::max(1, (bottom - top) / std::max(1, rowHeight))),
      count_(std::max(0, count)) {}

int Pager::pageCount() const { return std::max(1, (count_ + perPage_ - 1) / perPage_); }
void Pager::next() { page_ = std::min(page_ + 1, pageCount() - 1); }
void Pager::prev() { page_ = std::max(page_ - 1, 0); }
void Pager::show(int index) { page_ = std::max(0, std::min(index / perPage_, pageCount() - 1)); }

std::string neighbour(const std::vector<std::string>& ids, const std::string& id, int step) {
    const auto it = std::find(ids.begin(), ids.end(), id);
    if (it == ids.end()) return "";
    const long at = (it - ids.begin()) + step;
    return at < 0 || at >= static_cast<long>(ids.size()) ? "" : ids[at];
}

int pagerBottom(int top, int screenBottom, int footerHeight, int rowHeight, int count) {
    int fit = (screenBottom - top) / std::max(1, rowHeight);
    return count <= fit ? screenBottom : screenBottom - footerHeight;
}

int searchRank(const App& app, const std::string& query, const std::string& lang) {
    std::string names = app.id, rest = categoryName(app.category) + " " + app.author;
    for (const auto& n : app.name) names += " " + n.second;
    for (const std::string& l : {lang, std::string("en")}) rest += " " + pick(app.summary, l) + " " + pick(app.description, l);
    names = foldText(names);
    rest = foldText(rest);
    std::istringstream words(foldText(query));
    int rank = -1;
    for (std::string w; words >> w;) {
        const bool named = names.find(w) != std::string::npos;
        if (!named && rest.find(w) == std::string::npos) return -1;
        rank = std::max(rank, named ? 0 : 1);
    }
    return rank;
}

bool hasWords(const std::string& text, const std::string& query) {
    const std::string in = foldText(text);
    std::istringstream words(foldText(query));
    int found = 0;
    for (std::string w; words >> w; ++found)
        if (in.find(w) == std::string::npos) return false;
    return found > 0;
}

int newsCount(const std::vector<const App*>& apps, long long seen) {
    return static_cast<int>(std::count_if(apps.begin(), apps.end(), [seen](const App* a) { return std::max(a->added, a->updated) > seen; }));
}

std::string askAbout(std::map<std::string, long long>& since, const std::vector<std::string>& installed,
                     const std::vector<std::string>& doubtful, long long now) {
    const long long WAIT = 3 * 24 * 60 * 60;
    auto in = [](const std::vector<std::string>& ids, const std::string& id) {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    };
    for (auto it = since.begin(); it != since.end();) it = in(installed, it->first) ? std::next(it) : since.erase(it);
    for (const std::string& id : installed) {
        long long& t = since.insert({id, now}).first->second;
        t = std::min(t, now);  // the clock was moved
    }
    std::string chosen;
    for (auto& s : since) {
        if (!s.second || now - s.second < WAIT || !in(doubtful, s.first)) continue;
        s.second = chosen.empty() ? 0 : now;  // the others later
        if (chosen.empty()) chosen = s.first;
    }
    return chosen;
}

int busyPercent(long long now, long long total, int elapsedSeconds) {
    if (total > 0) return static_cast<int>(std::min(100LL, now * 100 / total));
    return static_cast<int>(95.0 * (1.0 - std::exp(-elapsedSeconds / 40.0)));  // never looks finished
}

AutoCheck autoCheck(bool enabled, bool online, long long age) {
    if (!enabled || (age >= 0 && age < (online ? 1 : 24) * 60 * 60)) return AutoCheck::No;
    return online ? AutoCheck::Check : AutoCheck::ConnectFirst;
}

namespace {
std::string formatDate(long long serial, const char* format) {
    std::tm t = {};
    t.tm_min = static_cast<int>(serial % 100);
    t.tm_hour = static_cast<int>(serial / 100 % 100);
    t.tm_mday = static_cast<int>(serial / 10000 % 100);
    t.tm_mon = static_cast<int>(serial / 1000000 % 100) - 1;
    t.tm_year = static_cast<int>(serial / 100000000) - 1900;
    char text[64];
    return std::string(text, std::strftime(text, sizeof text, format, &t));
}
}  // namespace

std::string catalogDate(long long serial) {
    return serial < 200000000000LL ? "#" + std::to_string(serial) : formatDate(serial, T("date_format"));
}

std::string catalogName(const Catalog& c) {
    const std::string date = catalogDate(c.serial);
    return c.version.empty() ? date : c.version + " (" + date + ")";
}

std::string sizeText(long long bytes) {
    if (bytes <= 0) return "";
    const long long kb = (bytes + 1023) / 1024;
    if (kb < 1024) return std::to_string(kb) + " kB";
    const long long tenths = (bytes * 10 + 512 * 1024) / (1024 * 1024);
    return std::to_string(tenths / 10) + T("decimal_point") + std::to_string(tenths % 10) + " MB";
}

std::string categoryName(const std::string& category) {
    const std::string key = "cat_" + category;
    const char* name = T(key.c_str());
    return key == name ? category : name;
}

Languages languageNames(const std::vector<std::string>& codes, const std::string& current, size_t max) {
    static const struct {
        const char *code, *name;
    } NAMES[] = {{"en", "English"},    {"de", "Deutsch"},    {"fr", "Français"},   {"es", "Español"},     {"it", "Italiano"},
                 {"ru", "Русский"},    {"pt", "Português"},  {"pl", "Polski"},     {"uk", "Українська"},  {"nl", "Nederlands"},
                 {"tr", "Türkçe"},     {"cs", "Čeština"},    {"sk", "Slovenčina"}, {"hu", "Magyar"},      {"ro", "Română"},
                 {"sv", "Svenska"},    {"da", "Dansk"},      {"no", "Norsk"},      {"fi", "Suomi"},       {"hr", "Hrvatski"},
                 {"sl", "Slovenščina"}};
    Languages out;
    size_t shown = 0;
    for (const auto& n : NAMES) {
        if (std::find(codes.begin(), codes.end(), n.code) == codes.end()) continue;
        if (n.code == current) {
            out.own = n.name;
        } else if (shown < max) {
            out.others += (shown++ ? ", " : "") + std::string(n.name);
        }
    }
    const size_t more = codes.size() - shown - (out.own.empty() ? 0 : 1);  // also those without a name here
    if (more) out.others += (out.others.empty() ? "+" : " +") + std::to_string(more);
    return out;
}

namespace {
std::string readerName(const std::string& model) {  // "743k3" -> "PB743K3"
    std::string out = "PB";
    for (char c : model) out += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    return out;
}
}  // namespace

std::string confirmedModels(const App& app, size_t max, bool firmware) {
    std::vector<std::pair<std::string, int>> models(app.confirmed.begin(), app.confirmed.end());
    std::stable_sort(models.begin(), models.end(),
                     [](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) { return a.second > b.second; });
    std::string out;
    for (size_t i = 0; i < models.size() && i < max; ++i) {
        out += (i ? ", " : "") + readerName(models[i].first);
        std::string more = models[i].second > 1 ? std::to_string(models[i].second) : "";
        const auto known = app.confirmedFirmware.find(models[i].first);
        if (firmware && known != app.confirmedFirmware.end()) {
            const std::string &low = known->second.front(), &high = known->second.back();
            more += (more.empty() ? "" : ", ") + Tf("firmware_range", (low == high ? low : low + " – " + high).c_str());
        }
        if (!more.empty()) out += " (" + more + ")";
    }
    if (models.size() > max) out += " +" + std::to_string(models.size() - max);
    return out;
}

std::string confirmation(const std::string& app, const std::string& version, const Device& device, const std::string& secret,
                         bool undo) {
    if (device.model.empty() || secret.empty()) return "";
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddNumberToObject(root.get(), "format", 1);
    cJSON_AddStringToObject(root.get(), "app", app.c_str());
    cJSON_AddStringToObject(root.get(), "version", version.c_str());
    cJSON_AddStringToObject(root.get(), "model", device.model.c_str());
    cJSON_AddStringToObject(root.get(), "firmware", device.firmware.c_str());
    const std::string key = sha256Hex(secret + "\n" + app + "\n" + device.model);
    cJSON_AddStringToObject(root.get(), "id", sha256Hex(key).substr(0, 16).c_str());
    if (undo) cJSON_AddStringToObject(root.get(), "undo", key.c_str());
    std::unique_ptr<char, void (*)(void*)> text(cJSON_PrintUnformatted(root.get()), cJSON_free);
    return text ? text.get() : "";
}

std::string rating(const std::string& app, const std::string& version, const Device& device, const std::string& secret, int stars,
                   int round) {
    if (device.model.empty() || secret.empty() || stars < 0 || stars > 5 || round < 0) return "";
    auto key = [&](int n) { return sha256Hex(secret + "\nstars\n" + app + "\n" + std::to_string(n)); };
    std::unique_ptr<cJSON, void (*)(cJSON*)> root(cJSON_CreateObject(), cJSON_Delete);
    cJSON_AddNumberToObject(root.get(), "format", 2);
    cJSON_AddStringToObject(root.get(), "app", app.c_str());
    cJSON_AddStringToObject(root.get(), "version", version.c_str());
    cJSON_AddStringToObject(root.get(), "model", device.model.c_str());
    cJSON_AddStringToObject(root.get(), "firmware", device.firmware.c_str());
    cJSON_AddNumberToObject(root.get(), "stars", stars);
    cJSON_AddStringToObject(root.get(), "id", sha256Hex(key(round)).substr(0, 16).c_str());
    if (round) cJSON_AddStringToObject(root.get(), "replaces", key(round - 1).c_str());
    std::unique_ptr<char, void (*)(void*)> text(cJSON_PrintUnformatted(root.get()), cJSON_free);
    return text ? text.get() : "";
}

int ratingCount(const App& app) {
    int n = 0;
    for (const int s : app.stars) n += s;
    return n;
}

int ratingTenths(const App& app) {
    const int n = ratingCount(app);
    long long sum = 0;
    for (int i = 0; i < 5; ++i) sum += static_cast<long long>(app.stars[i]) * (i + 1);
    return n ? static_cast<int>((sum * 10 + n / 2) / n) : 0;
}

std::string ratingText(const App& app) {
    const int t = ratingTenths(app);
    return t ? std::to_string(t / 10) + T("decimal_point") + std::to_string(t % 10) + " (" + numberText(ratingCount(app)) + ")" : "";
}

int reviewCount(const App& app) {
    int n = static_cast<int>(app.comments.size());
    for (const auto& m : app.confirmed) n += m.second;
    return n;
}

std::string commentHeader(const Comment& c) {
    std::string out;
    for (const std::string& s : {c.by, c.model.empty() ? "" : readerName(c.model), c.version, c.date})
        if (!s.empty()) out += (out.empty() ? "" : " · ") + s;
    return out;
}

std::string readersText(const App& app, const std::string& platform) {
    std::set<std::string> platforms;
    for (const Build& b : app.builds) platforms.insert(b.platform);
    if (platforms.empty()) return "";
    std::string low, high;
    bool anyLow = false, anyHigh = false;  // a package without the limit
    for (const Build& b : app.builds) {
        if (platforms.count(platform) && b.platform != platform) continue;
        if (b.minFirmware.empty()) anyLow = true;
        else if (low.empty() || compareVersions(b.minFirmware, low) < 0) low = b.minFirmware;
        if (b.maxFirmware.empty()) anyHigh = true;
        else if (high.empty() || compareVersions(b.maxFirmware, high) > 0) high = b.maxFirmware;
    }
    if (anyLow) low.clear();
    if (anyHigh) high.clear();
    const std::string out = T(platforms.size() > 1 ? "readers_all" : *platforms.begin() == "rk3566" ? "readers_rk3566" : "readers_most");
    if (low.empty() && high.empty()) return out;
    return out + " · " + (high.empty()  ? Tf("firmware_from", low.c_str())
                          : low.empty() ? Tf("firmware_to", high.c_str())
                                        : Tf("firmware_range", low == high ? low.c_str() : (low + " – " + high).c_str()));
}

std::string fitText(const Compatibility& c) {
    if (c.fit == Fit::Tested) return c.firmware.empty() ? T("fit_tested") : Tf("fit_tested_firmware", c.firmware.c_str());
    if (c.fit == Fit::Likely) return T(c.similar ? "fit_similar" : "fit_likely");
    if (c.why == Why::FirmwareOld) return Tf("fit_old", c.firmware.c_str());
    if (c.why == Why::FirmwareNew) return Tf("fit_new", c.firmware.c_str());
    return T("fit_platform");
}

bool offered(State state, const Compatibility& c) { return state != State::None || c.fit != Fit::No; }

std::string rowText(const App& app, State state, const Compatibility& c, const std::string& lang) {
    const char* what = state == State::Update      ? "state_update"
                       : state == State::Installed ? "state_installed"
                       : state == State::Changed   ? "state_installed"
                       : state == State::Manual    ? "state_manual"
                                                   : nullptr;
    if (what) return std::string(T(what)) + " · " + pick(app.summary, lang);
    if (c.fit == Fit::No) return fitText(c);
    return std::string(T(c.fit == Fit::Tested ? "row_tested" : "row_likely")) + " · " + pick(app.summary, lang);
}

std::string newsText(const App& app, const std::string& lang) {
    const bool update = app.updated > app.added;
    return Tf(update ? "updated_on" : "added_on", formatDate(update ? app.updated : app.added, T("day_format")).c_str()) + " · " +
           pick(app.summary, lang);
}

std::string dayText(const std::string& day) {
    int y = 0, m = 0, d = 0, end = 0;
    if (day.size() != 10 || std::sscanf(day.c_str(), "%4d-%2d-%2d%n", &y, &m, &d, &end) != 3 || end != 10 || y < 2000 || m < 1 || m > 12 ||
        d < 1 || d > 31)
        return "";
    const std::string format = T("date_format");  // the day comes before the time
    return formatDate((y * 10000LL + m * 100 + d) * 10000, format.substr(0, format.rfind(' ')).c_str());
}

std::string numberText(long long n) {
    std::string s = std::to_string(n);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(i, "\xC2\xA0");
    return s;
}

std::vector<std::string> readAppList(const std::string& text) {
    std::vector<std::string> ids;
    std::istringstream lines(startsWith(text, "\xEF\xBB\xBF") ? text.substr(3) : text);  // an editor may have added the mark
    for (std::string line; std::getline(lines, line);) {
        std::string id;
        std::istringstream(line.substr(0, line.find('#'))) >> id;
        if (!id.empty() && std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    return ids;
}

std::string writeAppList(const std::vector<std::string>& ids, const Catalog& catalog, const std::string& lang) {
    std::string out = "# PB Community Market\n# " + std::string(T("app_list_hint")) + "\n";
    for (const std::string& id : ids) {
        const App* a = catalog.find(id);
        out += id + (a ? "  # " + pick(a->name, lang) : "") + "\n";
    }
    return out;
}

std::string changeAppList(const std::string& text, const std::string& id, bool present, const Catalog& catalog, const std::string& lang) {
    std::vector<std::string> ids = readAppList(text);
    ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
    if (present) ids.push_back(id);
    return writeAppList(ids, catalog, lang);
}

std::string errorText(const std::string& err, const Catalog& catalog, const std::string& lang) {
    auto is = [&](const char* prefix) { return startsWith(err, prefix); };
    if (is("conflict: ")) {
        const std::string id = err.substr(std::strlen("conflict: "));
        const App* other = catalog.find(id);
        return Tf("err_conflict", (other ? pick(other->name, lang) : id).c_str());
    }
    if (is("package: not the approved")) return T("err_changed");
    if (is("package: ")) return Tf("err_package", err.c_str() + std::strlen("package: "));
    if (is("catalog: not published")) return T("err_unpublished");
    if (is("catalog: newer format")) return T("err_format");
    if (is("catalog: ")) return T("err_catalog");
    if (is("no space")) return T("err_space");
    if (is("write: ") || is("cannot write")) return T("err_write");
    if (is("curl ")) return T("err_network");
    if (is("HTTP ")) return Tf("err_server", err.c_str());
    return Tf("err_other", err.c_str());
}

namespace {
const char* const FORMS = "https://github.com/misko903/pocketbook-market/issues/new?template=";
}

std::string developerUrl(const App& app, const std::string& version, const std::string& model, const std::string& firmware) {
    if (!startsWith(app.source, "https://github.com/")) return app.source;
    std::string about = pick(app.name, "en") + (version.empty() ? "" : " " + version);
    for (const std::string& s : {model, firmware})
        if (!s.empty()) about += ", " + s;
    const std::string form = app.source + "/issues/new", url = form + "?body=" + urlEncode(about + "\n\n");
    return url.size() <= QR_MAX_BYTES ? url : form;
}

std::string addAppUrl() { return std::string(FORMS) + "appka.yml"; }

std::string feedbackUrl(Feedback kind, const std::string& app, const std::string& version, const std::string& model,
                        const std::string& firmware) {
    const std::string form = std::string(FORMS) +
                             (kind == Feedback::Bug ? "chyba.yml" : kind == Feedback::Works ? "funguje.yml" : kind == Feedback::Comment ? "komentar.yml" : "napad.yml");
    if (kind == Feedback::Idea) return form;
    std::string url = form;
    // in the order of importance: what does not fit any more is left for the user to write
    auto add = [&url](const char* field, const std::string& value) {
        const std::string part = std::string("&") + field + "=" + urlEncode(value);
        if (!value.empty() && url.size() + part.size() <= QR_MAX_BYTES) url += part;
    };
    add("app", app);
    add("model", model);
    add("version", version);
    add("firmware", firmware);
    return url;
}

}  // namespace mk
