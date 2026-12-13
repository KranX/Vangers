#ifndef VANGERS_UI_UI_TEST_H
#define VANGERS_UI_UI_TEST_H

#include "ui_renderer.h"

#include <string>

namespace vangers::ui {

// Deterministic live UI scenario runner (TEST-13). Enabled with
// `--ui-test=<scenario>`; it drives LayoutUiRenderer by named actions, renders
// frames, saves BMP screenshots and dumps textual state without OS input.
class UiTestHarness {
  public:
	bool Enabled() const;
	// Returns false and fills `error` on the first invalid command. The caller
	// decides how to terminate the process.
	bool Run(LayoutUiRenderer &renderer, std::string *error = nullptr);
};

} // namespace vangers::ui

#endif // VANGERS_UI_UI_TEST_H
