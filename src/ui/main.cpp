#include <inkview.h>

#include "app.h"

namespace {

mk::Ui* ui = nullptr;

int handler(int type, int par1, int par2) {
    if (!ui) ui = new mk::Ui();
    return ui->onEvent(type, par1, par2);
}

}  // namespace

int main() {
    mk::appLog("main %s", MK_VERSION);  // a missing log line means the program never started
    InkViewMain(handler);
    return 0;
}
