#ifndef VANGERS_UI_ACTINT_PANEL_DRAW_H
#define VANGERS_UI_ACTINT_PANEL_DRAW_H

struct InfoPanel;

namespace vangers::ui {

// Draws one live ActInt InfoPanel with the original primitives. The body used
// to live in InfoPanel::redraw(); the native panel still owns its rows and the
// call site, while the UI layer owns the pixel implementation.
void DrawActIntInfoPanel(InfoPanel *panel);

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_PANEL_DRAW_H
