#ifndef VANGERS_UI_LAYOUT_SOURCE_H
#define VANGERS_UI_LAYOUT_SOURCE_H

#include "script/ui_model.h"

#include <string>

namespace vangers::ui {

// Resolves the scripts directory that contains ui/layouts. Shared by the
// scripting-off fallback and the source-first ACS screen loader.
std::string LayoutSourceRoot();

// Loads the TOML embedded in a `scripts/ui/layouts/<name>.lua` source file
// without starting the Lua engine. This is the scripting-off fallback for the
// ACS pause/save screens: the layout file stays the source of truth, while the
// C++ renderer builds the same native object graph when the live session is
// unavailable.
bool LoadLayoutSource(
	const std::string &path,
	bool russian,
	script::UiScreenModel *screen,
	std::string *error
);

// Resolves the small set of ACS labels that the pause/save screens need when
// the Lua text catalog is unavailable. The values mirror scripts/ui/text.lua
// in UTF-8; BuildAcsScreen converts them to the legacy CP866 encoding.
bool LookupAcsFallbackText(const std::string &key, bool russian, std::string *text);

} // namespace vangers::ui

#endif // VANGERS_UI_LAYOUT_SOURCE_H
