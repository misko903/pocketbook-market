// Icons (Material Design Icons, pre-rendered bitmaps; independent of the fonts on the device).
#pragma once

namespace kn {

enum class Icon {
    None,
    Books,      // my loans
    Download,
    Trash,
    Gear,       // settings
    Info,
    Check,
    Plus,
    Up,
    Folder,
    Memory,     // internal storage
    SdCard,
    BookFull,   // downloaded loan
    BookEmpty,  // not downloaded
    Mail,
    Key,
    Logout,
    Back,       // header "‹"
    Next,       // pager "›"
    Exit,       // leave the application
    Update,     // automatic updates
    Search,     // library catalogue
    App,        // the application icon (app_icon_data.inc)
};

// Draws the icon into the square (x, y, size, size).
void drawIcon(Icon icon, int x, int y, int size, int color);

}  // namespace kn
