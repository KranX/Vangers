#ifndef VANGERS_UI_ISCREEN_SOURCE_H
#define VANGERS_UI_ISCREEN_SOURCE_H

#include <string>

namespace vangers::ui {

// Builds the native iScreen dispatcher graph from the generated
// scripts/data/iscreen TOML that replaces the compiled oftr*.uib containers.
bool LoadSourceIScreen(bool russian, std::string *error);

bool SourceIScreenActive();

} // namespace vangers::ui

#endif // VANGERS_UI_ISCREEN_SOURCE_H
