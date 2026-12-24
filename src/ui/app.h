// The application: screens drawn with InkView. Downloads and installations run in a background thread while the
// progress window with a Cancel button is shown; the main thread does not touch installer_ meanwhile.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "catalog.h"
#include "icons.h"
#include "installer.h"
#include "view.h"

namespace mk {

class Ui {
public:
    Ui();
    int onEvent(int type, int par1, int par2);
    void pollTask();    // timer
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
    enum class Screen { Main, List, Detail, About };
    enum class Filter { All, Updates, Installed, Category, Unsuitable };
    struct Row {
        std::string title, subtitle;
        Icon icon;
        std::function<void()> action;
    };
    struct Button {
        int x, y, w, h;
        std::string text;
        bool strong;
        std::function<void()> action;
    };

    void loadCatalog();  // the newer of the built-in and the downloaded one
    void refreshCatalog();
    State stateOf(const App& a) const;
    std::vector<const App*> filtered(Filter f, const std::string& category) const;

    void open(Screen s);
    void back();
    void draw();
    void buildRows();
    void drawHeader();
    void drawRow(int index);
    void drawDetail();
    void drawAbout();
    void drawButtons();
    void tap(int x, int y);
    void turn(int step);

    void install(const App& app);  // also update and reinstall
    void askRemove(const App& app);
    void remove(const App& app, bool withData);
    void run(const std::string& text, std::function<bool(Task&, std::string&)> work,
             std::function<void(bool, const std::string&)> finish);
    bool online();
    void error(const std::string& err);

    void prepareFiles();  // certificates and icons of the market, its own entry in the menu
    void changeMenu(const std::function<bool(const std::string&, std::string&)>& change);

    Catalog catalog_;
    Installer installer_;
    Device device_;
    std::string lang_;
    Screen screen_ = Screen::Main;
    Filter filter_ = Filter::All;
    std::string category_, appId_;
    int listPage_ = 0, startPage_ = 0;
    std::vector<Row> rows_;
    std::vector<Button> buttons_;
    std::unique_ptr<Pager> pager_;
    std::unique_ptr<Task> task_;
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
