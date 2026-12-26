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
    Web,
    App,     // the application icon (app_icon_data.inc)
};

// Draws the icon into the square (x, y, size, size).
void drawIcon(Icon icon, int x, int y, int size, int color);
// The same for the icon of an application (appicon.h); false when text is not one. Decoded and scaled only once.
bool drawAppIcon(const std::string& text, int x, int y, int size);
// The picture in the middle of the area, scaled down when it is larger, with a thin frame.
void drawPicture(const Picture& p, int x, int y, int w, int h);

}  // namespace mk
