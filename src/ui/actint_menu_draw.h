#ifndef VANGERS_UI_ACTINT_MENU_DRAW_H
#define VANGERS_UI_ACTINT_MENU_DRAW_H

struct fncMenu;

namespace vangers::ui {

// Draws one live fncMenu with the original ActInt primitives. The body used to
// live in fncMenu::redraw(); moving it into the UI layer keeps the native call
// site pixel-identical while the layout becomes the drawing owner.
void DrawActIntMenu(fncMenu *menu);

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_MENU_DRAW_H
