#ifndef VANGERS_UI_ACTINT_MENU_SOURCE_H
#define VANGERS_UI_ACTINT_MENU_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the ActInt function menus from the generated source data in
// scripts/data/actint/menus/<variant>.lua: the game menuList entries (including
// the item/teleport submenus), the iScreen i_menuList entries and the menus
// attached to iScreen item prototypes. The native menus created by the compiled
// .uib loader are used as the fallback and as the parity oracle: their content is
// compared field by field and then swapped in place so every existing pointer
// keeps pointing at the same menu. On a parse or validation failure the compiled
// menus stay untouched.
bool LoadSourceActIntMenus(bool russian, bool low_res, std::string *error);

// True after the source-built menus replaced the compiled menu contents.
bool SourceActIntMenusActive();

// First difference between the source-built menus and the compiled menus that
// were active before the swap, or "ok". The comparison is migration scaffolding
// and goes away with the compiled menu block.
std::string SourceActIntMenusParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_MENU_SOURCE_H
