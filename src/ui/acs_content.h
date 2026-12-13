#ifndef VANGERS_UI_ACS_CONTENT_H
#define VANGERS_UI_ACS_CONTENT_H

#include "script/ui_model.h"

#include <string>

struct aciScreen;

namespace vangers::ui {

// Builds a native ACS screen from the source-first layout content. The
// objects, resources and text are the same ones the old ACS compiler produced;
// only the loader changed. Returns false with a message for invalid content.
bool BuildAcsScreen(
	const script::UiScreenModel &model,
	aciScreen **screen,
	std::string *error = nullptr
);

// Releases a screen created by BuildAcsScreen. The object/resource lists are
// owned by aciScreen.
void FreeAcsScreen(aciScreen *screen);

} // namespace vangers::ui

#endif // VANGERS_UI_ACS_CONTENT_H
