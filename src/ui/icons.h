// Icons of the screens: bitmaps drawn by tools/make_ui_icons.py, independent of the fonts on the device.
#pragma once
#include <string>

#include "picture.h"

namespace mk {

enum class Icon {
    None,
    Download,
    Gear,    // settings
    Info,
    Check,   // installed
    Plus,
    Folder,
    Mail,
    Back,    // header "‹"
    Next,    // pager "›"
    Exit,    // leave the application
    Update,
    Apps,    // all of them
    More,
    Library,  // the categories
    Reading,
    Audio,
    Tools,
    Games,
    Newspaper,
    Notes,
    Web,
    Search,
    New,     // what is new
    On,      // a switch
    Off,
    Picture,
    Reviews,
    Popular,
    Save,
    Undo,    // the previous version
    Trash,
    Moon,    // dark mode
    Star,    // given; one that is not is Icon::New
    App,     // the application icon (app_icon_data.inc)
};

// Since 6.8 the firmware itself inverts the whole screen in its dark mode, for the programs that allow it. This allows it
// and returns false when the firmware does not know it.
bool followDarkMode();
bool inverted();  // now; what is to be seen as it is, a picture or a QR code, has to be drawn as a negative
const int EVT_INVERTED = 268;  // EVT_SCREEN_INVERSION_MODE_CHANGED, not in the SDK used here

// Dark mode of the market itself, for the older firmware: light on black, only its windows and keyboard stay light.
void setDark(bool on);
bool isDark();
int shade(int gray);  // the gray of the light screens as it is shown now
inline int ink() { return shade(0x000000); }
inline int paper() { return shade(0xffffff); }
inline int muted() { return shade(0x555555); }  // less important texts
inline int faint() { return shade(0xaaaaaa); }  // thin lines and what cannot be used

// Draws the icon into the square (x, y, size, size); color and background are grays as they are shown.
void drawIcon(Icon icon, int x, int y, int size, int color, int background = paper());
// The same for the icon of an application (appicon.h); false when text is not one. Decoded and scaled only once.
bool drawAppIcon(const std::string& text, int x, int y, int size);
// The picture in the middle of the area, scaled down when it is larger, with a thin frame.
void drawPicture(const Picture& p, int x, int y, int w, int h);

}  // namespace mk
