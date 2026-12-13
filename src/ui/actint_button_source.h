#ifndef VANGERS_UI_ACTINT_BUTTON_SOURCE_H
#define VANGERS_UI_ACTINT_BUTTON_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static aButton fields (list, id, type, geometry, anchor,
// control id, flags, action, event data, active time, prompt, frame sequence
// name and BML frame header) from the generated source data in
// scripts/data/actint/hud_buttons/<variant>.lua. Frame buffers, scan keys and
// the pressed/animation counters remain runtime state and are not replaced.
// The compiled buttons are the fallback and the parity oracle: their static
// fields are compared and swapped in place before ActInt init, so list
// positions and every call site stay valid.
bool LoadSourceActIntButtons(bool russian, bool low_res, std::string *error);

// True after the source-built button fields replaced the compiled ones.
bool SourceActIntButtonsActive();

// First difference between the source fields and the compiled buttons that
// were active before the swap, or "ok". The comparison is migration scaffolding
// and goes away with the compiled button block.
std::string SourceActIntButtonsParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_BUTTON_SOURCE_H
