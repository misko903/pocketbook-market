// The application: screens drawn with InkView. Downloads and installations run in a background thread while the
// progress window with a Cancel button is shown; the main thread does not touch installer_ meanwhile.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "catalog.h"
#include "icons.h"
#include "installer.h"
#include "qr.h"
#include "view.h"

namespace mk {

class Ui {
public:
    Ui();
    int onEvent(int type, int par1, int par2);
    void pollTask();    // timer
    void pollQuiet();   // timer
    void cancelTask();  // the Cancel button of the progress window

    struct Task {
        std::atomic<bool> cancel{false}, done{false};
        std::atomic<long long> now{0}, total{0};
        std::mutex mutex;
        std::string text;
        bool ok = false;
        std::string err;
        void setText(const std::string& t) {
            std::lock_guard<std::mutex> lock(mutex);
            text = t;
        }
    };

private:
    enum class Screen { Main, More, List, Detail, About, Shots, Settings, Feedback, Address, Web };
    enum class Filter { All, Updates, Installed, Category, Unsuitable };
    struct Row {
        std::string title, subtitle;
        Icon icon;
        std::function<void()> action;
        std::string appIcon;  // drawn on the left; icon then tells the state on the right
        int toggle = -1;      // 0, 1: a switch on the right, off or on
        std::string id;       // of the application
        int count = -1;       // of applications, on the right
    };
    struct Button {
        int x, y, w, h;
        std::string text;
        bool strong;
        std::function<void()> action;
    };

    struct Spot {  // what can be tapped or chosen with the keys, from the top to the bottom
        int x, y, w, h;
        std::function<void()> action;
        bool button;
    };

    void loadCatalog();  // the newer of the built-in and the downloaded one
    void refreshCatalog(std::function<void()> finish = nullptr);  // finish instead of the usual message
    // Downloads the catalogue, checks and stores it. Runs in a background thread.
    static void addOwn(Catalog& catalog);  // the stored new versions signed by the robot
    static bool fetchCatalog(const std::atomic<bool>* cancel, long long current, Catalog& out, std::string& err);
    State stateOf(const App& a) const;
    std::vector<const App*> filtered(Filter f, const std::string& category) const;

    void open(Screen s);
    void back();
    void draw();
    void buildRows();
    void drawHeader();
    void drawFooter(int page, int count);
    void drawRow(int index);
    void drawBar();  // More and Exit at the bottom of the main menu
    void drawDetail();
    void drawAbout();
    void drawShot();
    void openWeb(const std::string& url);  // in the browser of the reader, else as a QR code
    void openFeedback(const std::string& appId);  // about an application, or MARKET_ID
    void showAddress(const std::string& text, const std::string& url);  // as a QR code for a phone
    void drawAddress();
    void drawButtons();
    void tap(int x, int y);
    void turn(int step);
    void key(int code);
    void moveFocus(int step);  // readers with arrow keys: the frame around the chosen row or button
    void drawFocus(int color, bool update);
    void press(int spot);

    void install(const App& app);  // also update and reinstall
    void updateAll(std::vector<std::string> ids, int done);  // one after another, stops at the first error
    void startInstall(const App& app, std::function<void(bool, const std::string&)> finish);
    void launch(const App& app);
    bool startTask(const std::string& path, const std::string& id, const std::string& name);
    void restart(const std::string& version);  // of the market, after its update
    void showShots(const App& app);  // downloads the missing ones first
    void checkQuietly();  // see autoCheck in view.h
    bool autoRefresh() const;
    void setAutoRefresh(bool on);
    void askRemove(const App& app);
    void remove(const App& app, bool withData);
    void run(const std::string& text, std::function<bool(Task&, std::string&)> work,
             std::function<void(bool, const std::string&)> finish);
    bool online();
    void drawConnecting();
    void error(const std::string& err);

    void writeIcons(const App& app);
    bool refreshMenu();   // icons, titles and groups of what is installed; true when one went to another group
    // The firmware may read its menu only when the reader starts: the applications added since then have a note.
    void loadWaiting();
    void setWaiting(const std::string& id, bool waiting);
    void prepareFiles();  // certificates and icons of the market, its own entry in the menu
    bool changeMenu(const std::function<bool(const std::string&, std::string&)>& change);

    Catalog catalog_;
    Installer installer_;
    Device device_;
    std::string lang_;
    std::set<std::string> waiting_;
    Screen screen_ = Screen::Main;
    Filter filter_ = Filter::All;
    std::string category_, appId_;
    std::string feedbackId_;
    Screen addressFrom_ = Screen::Feedback;  // the screen with the row that opened the address
    std::string addressText_;
    QrCode addressQr_;
    int shot_ = 0;  // the screenshot shown
    int listPage_ = 0, startPage_ = 0;
    std::vector<Row> rows_;
    std::vector<Button> buttons_;
    std::vector<Spot> spots_;
    std::vector<std::string> listIds_;  // the applications of the last list, for turning between their details
    std::string showId_;                // the list opens on the page with this application
    bool keys_ = false;                 // controlled with the arrow keys now
    int focus_ = -1;                    // in spots_, -1: no frame
    std::unique_ptr<Pager> pager_;
    std::unique_ptr<Task> task_;
    struct Quiet {
        std::atomic<bool> cancel{false}, done{false};
        bool ok = false;
        Catalog catalog;
        std::string err;
    };
    std::unique_ptr<Quiet> quiet_;
    std::thread quietThread_;
    std::thread thread_;
    std::function<void(bool, const std::string&)> finish_;
    long long taskStart_ = 0;
    std::string progressText_;
    int progressPercent_ = -1;
    bool started_ = false;
    int width_ = 0, height_ = 0, headerH_ = 0, footerH_ = 0, rowH_ = 0, margin_ = 0;
};

void appLog(const char* fmt, ...);

}  // namespace mk
