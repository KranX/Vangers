#ifndef VANGERS_UI_ACTINT_BITMAP_SOURCE_H
#define VANGERS_UI_ACTINT_BITMAP_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the ActInt camera bitmap menus from the generated source data in
// scripts/data/actint/bitmaps/<low|high>.lua. The static aciBitmapMenu fields
// (id, size, active time, flags) and the aciBitmapMenuItem static fields (id,
// source position and BML file name) are compared and swapped in place before
// ActInt init. The BML size/state data, the loaded pixels, the current camera
// option state and the submenu owner remain runtime state.
bool LoadSourceActIntBitmapMenus(bool low_res, std::string *error);

// True after the source-built bitmap menus replaced the compiled contents.
bool SourceActIntBitmapMenusActive();

// First difference between the source-built bitmap menus and the compiled ones
// that were active before the swap, or "ok". The comparison is migration
// scaffolding and goes away with the compiled bitmap menu block.
std::string SourceActIntBitmapMenusParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_BITMAP_SOURCE_H
