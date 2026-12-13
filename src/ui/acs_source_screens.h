#ifndef VANGERS_UI_ACS_SOURCE_SCREENS_H
#define VANGERS_UI_ACS_SOURCE_SCREENS_H

#include <string>

namespace vangers::ui {

// Builds the five ACS pause/save screens (ACS_PAUSE_SCREEN1/2 and
// ACS_SAVE_SCREEN0..2) from the source-first layout TOML instead of reading
// the compiled acs_low*.uib container. The dispatcher keeps the same screen
// IDs and object graph, so the native ACS helpers and the layout renderer can
// swap screens without special cases.
bool LoadSourceAcsScreens(std::string *error = nullptr);

} // namespace vangers::ui

#endif // VANGERS_UI_ACS_SOURCE_SCREENS_H
