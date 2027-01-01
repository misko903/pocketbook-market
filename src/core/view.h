// Screen-independent pieces of the interface.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "catalog.h"
#include "installer.h"

namespace mk {

// A list drawn as rows of equal height between top and bottom, page by page.
class Pager {
public:
    Pager(int top, int bottom, int rowHeight, int count);
    int perPage() const { return perPage_; }
    int pageCount() const;
    int page() const { return page_; }
    int first() const { return page_ * perPage_; }
    void next();
    void prev();
    void show(int index);     // turns to the page with this item

private:
    int perPage_, count_, page_ = 0;
};
// Bottom of the list area: the whole screen when all rows fit on it, else without the paging footer.
int pagerBottom(int top, int screenBottom, int footerHeight, int rowHeight, int count);

// Whether the market looks for a new catalogue by itself when it is opened: age are the seconds since the last time
// (negative: the clock was moved). Online once an hour; it switches Wi-Fi on for that at most once a day.
enum class AutoCheck { No, Check, ConnectFirst };
AutoCheck autoCheck(bool enabled, bool online, long long age);

// The id before or after the given one, "" at the ends and for an unknown one.
std::string neighbour(const std::vector<std::string>& ids, const std::string& id, int step);

// How well an application answers a search: -1 not at all, 0 by its name, 1 by its description, category or author.
// Every word must be there; accents and capitals do not matter.
int searchRank(const App& app, const std::string& query, const std::string& lang);
// The same for a text: whether every word is in it.
bool hasWords(const std::string& text, const std::string& query);
// How many of them were added or updated after the time seen (YYYYMMDDhhmm).
int newsCount(const std::vector<const App*>& apps, long long seen);

// Which application the user should be asked about, whether it works on this reader; "" = none now. since: installed
// applications and the time from which they are on the reader, 0 = asked already. New ones are added to it and the removed
// ones forgotten. doubtful: those nobody has confirmed on this model. One question in three days at most, one for each.
std::string askAbout(std::map<std::string, long long>& since, const std::vector<std::string>& installed,
                     const std::vector<std::string>& doubtful, long long now);

// The list of applications the user can take to another reader: a text file, one id on a line, "#" starts a remark.
std::vector<std::string> readAppList(const std::string& text);
std::string writeAppList(const std::vector<std::string>& ids, const Catalog& catalog, const std::string& lang);
// The list after one application was installed (present) or removed; the others stay, they may be yet to be installed.
std::string changeAppList(const std::string& text, const std::string& id, bool present, const Catalog& catalog, const std::string& lang);

int busyPercent(long long now, long long total, int elapsedSeconds);
// The serial of a catalogue is the time it was made, YYYYMMDDhhmm (the first eight were only counted).
std::string catalogDate(long long serial);
// "2026.12.7 (25. 12. 2026 14:10)", or only the date.
std::string catalogName(const Catalog& c);
std::string sizeText(long long bytes);  // "850 kB", "12,3 MB"
std::string categoryName(const std::string& category);
// The languages of an application by their own names: own is the current one, "" when it is not among them; others are at
// most max of the rest, the widespread ones first, and the number of those left out: "English, Deutsch +50".
struct Languages {
    std::string own, others;
};
Languages languageNames(const std::vector<std::string>& codes, const std::string& current, size_t max);
// "PB634 (3), PB635": the models on which users say it works, the most confirmed first, at most max of them.
// With the firmware, where it is known: "PB743K3 (2, firmware 6.8 – 6.10), PB635".
std::string confirmedModels(const App& app, size_t max, bool firmware = false);
// What the reader sends to WORKS_URL. secret: random, never sent; the hash made of it lets a confirmation count once and does
// not tell which ones came from the same reader. undo: takes the confirmation back; what the public identifier was made of
// goes with it, so that only the same reader can do it. "" when the model is not known.
std::string confirmation(const std::string& app, const std::string& version, const Device& device, const std::string& secret,
                         bool undo = false);
// The stars the user gives, sent to the same place; stars 0 only takes the last ones back. round: 0 for the first time, one
// more for every change. What the identifier of the round before was made of goes with it, so that only the same reader can
// replace its stars. The format 2 is there for a robot that does not know the stars: it would take them for a confirmation.
std::string rating(const std::string& app, const std::string& version, const Device& device, const std::string& secret, int stars,
                   int round);
int ratingCount(const App& app);
int ratingTenths(const App& app);              // the average in tenths, 43 = 4.3; 0 = nobody has rated it
std::string ratingText(const App& app);        // "4.3 (12)", "" when nobody has rated it
// Confirmations and comments together.
int reviewCount(const App& app);
// The line above a comment: "anna · PB634 · 0.3.10 · 2026-12-27", without what is not known.
std::string commentHeader(const Comment& c);
// "Tested on your model", "It should work", "Needs firmware 6.10 …"
std::string fitText(const Compatibility& c);
// "For: InkPad One, Verta, PocketBook Q · firmware 6.8 – 6.10": the readers with the processors of its packages, and the
// firmware of those for the platform of this one (of all of them when it has none).
std::string readersText(const App& app, const std::string& platform);
// Whether the lists offer the application: it runs on this reader, or it is already there.
bool offered(State state, const Compatibility& c);
// Second line of an application in a list.
std::string rowText(const App& app, State state, const Compatibility& c, const std::string& lang);
// The same in the list of news: "Updated Dec 27 · Library loans".
std::string newsText(const App& app, const std::string& lang);
std::string dayText(const std::string& day);  // "2026-12-26" as "26. 12. 2026"; "" when it is not a day
std::string numberText(long long n);  // "12 345", with spaces that do not break
// Text for the user instead of an error of the core, the network or the server.
std::string errorText(const std::string& err, const Catalog& catalog, const std::string& lang);

// The form on GitHub with what the reader knows filled in, short enough for a QR code (qr.h). app: its name.
enum class Feedback { Bug, Works, Idea, Comment };
// A new issue for the developer of the application, with the application and the reader on its first line.
std::string developerUrl(const App& app, const std::string& version, const std::string& model, const std::string& firmware);
std::string addAppUrl();  // the form for a new application
std::string feedbackUrl(Feedback kind, const std::string& app, const std::string& version, const std::string& model,
                        const std::string& firmware);

}  // namespace mk
