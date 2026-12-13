#ifndef VANGERS_UI_ACTINT_WIDGET_DRAW_H
#define VANGERS_UI_ACTINT_WIDGET_DRAW_H

struct aButton;
struct CounterPanel;
struct aIndData;

namespace vangers::ui {

// HUD widget draw implementations moved out of actint.cpp. The native widget
// objects still own their state and call sites; the UI layer owns the pixels.
void DrawActIntButton(aButton *button);
void DrawActIntCounter(CounterPanel *counter);
void DrawActIntIndicator(aIndData *indicator, int dx, int dy);

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_WIDGET_DRAW_H
