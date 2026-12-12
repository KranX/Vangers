#ifndef VANGERS_UI_SCREEN_CAPTURE_H
#define VANGERS_UI_SCREEN_CAPTURE_H

#include <string>

namespace vangers::ui {

// Saves the deterministic 800x600 iscreen buffer as a BMP using the current
// legacy palette. Shared by the menu harness and the in-game snapshot hooks.
bool SaveScreenBmp(const std::string &path, std::string *error);
// Raw 800x600 palette-index buffer. In-game screens can keep a live animated
// palette, so their pixel baseline compares indices instead of RGB.
bool SaveScreenIndexed(const std::string &path, std::string *error = nullptr);

} // namespace vangers::ui

#endif // VANGERS_UI_SCREEN_CAPTURE_H
