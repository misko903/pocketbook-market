#include <inkview.h>

#include <cstring>

#include "app.h"

namespace {

mk::Ui* ui = nullptr;

int handler(int type, int par1, int par2) {
    if (!ui) ui = new mk::Ui();
    return ui->onEvent(type, par1, par2);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && !std::strcmp(argv[1], "--check")) return 0;  // assets/market.sh asks if the libraries load
    mk::renameOldFiles();  // before the log is opened
    mk::appLog("main %s", MK_VERSION);  // a missing log line means the program never started
    InkViewMain(handler);
    return 0;
}
