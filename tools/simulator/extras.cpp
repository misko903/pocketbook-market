// The rest of InkView that the market needs and the stand-in does not have.
#include <cstdio>
#include <cstdlib>

#include "inkview.h"

namespace {
const char* env(const char* name, const char* fallback) {
    const char* v = std::getenv(name);
    return v ? v : fallback;
}
}  // namespace

extern "C" {
char* GetDeviceModel() { return const_cast<char*>(env("SIM_MODEL", "PB634")); }
char* GetSoftwareVersion() { return const_cast<char*>(env("SIM_FIRMWARE", "U634.6.10.3425")); }
int NetConnect(const char*) { return NET_OK; }
int NetConnectSilent(const char*) { return std::getenv("SIM_NO_WIFI") ? NET_FAIL : NET_OK; }
int DrawPanel(const ibitmap*, const char*, const char*, int) { return 0; }
void OpenProgressbar(int, const char* title, const char* text, int, iv_dialoghandler) {
    std::printf("PROGRESS %s: %s\n", title, text);
}
int UpdateProgressbar(const char* text, int percent) {
    std::printf("  %3d %% %s\n", percent, text);
    return 0;
}
void InvertAreaBW(int x, int y, int w, int h) { InvertArea(x, y, w, h); }
void Dialog3(int icon, const char* title, const char* text, const char* b1, const char* b2, const char* b3,
             iv_dialoghandler h) {
    std::printf("third button: %s\n", b3);
    Dialog(icon, title, text, b1, b2, h);
}
void CloseProgressbar() { std::printf("PROGRESS closed\n"); }
void DrawBitmap(int x, int y, const ibitmap* b) {
    for (int j = 0; j < b->height; j++)
        for (int i = 0; i < b->width; i++) {
            const int depth = b->depth & 0xff;
            const unsigned char* row = b->data + j * b->scanline;
            const int v = depth == 8 ? row[i] : depth == 4 ? ((row[i / 2] >> (i % 2 ? 0 : 4)) & 15) * 17 : 128;
            FillArea(x + i, y + j, 1, 1, v * 0x010101);
        }
}
}

#ifndef SIM_OLD_FIRMWARE
// Dark mode of the firmware since 6.8: SIM_DARK=1, or "dark" in the script switches it.
bool simInverted = false;
extern "C" void IvSetAppCapability(int) { simInverted = std::getenv("SIM_DARK") != nullptr; }
extern "C" bool IvGetScreenModeInversion() { return simInverted; }
extern "C" int simNegative(int change) { return simInverted ^= change != 0; }
#else
extern "C" int simNegative(int) { return 0; }
#endif

extern "C" {
int QueryNetwork() { return std::getenv("SIM_OFFLINE") ? 0 : NET_CONNECTED; }
int NewTask(const char* path, const char* const*, const char*, const char*, const ibitmap*, unsigned int) {
    std::printf("LAUNCH %s\n", path);
    return 1;
}
}
