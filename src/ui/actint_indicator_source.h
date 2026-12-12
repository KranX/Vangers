#ifndef VANGERS_UI_ACTINT_INDICATOR_SOURCE_H
#define VANGERS_UI_ACTINT_INDICATOR_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static aIndData fields (id, type, corner, geometry, flags,
// prompt and optional BML name) from the generated source data in
// scripts/data/actint/hud_indicators/<variant>.lua. Values, colors and value
// pointers remain runtime state and are not replaced. The compiled indicators
// are the fallback and the parity oracle: their static fields are compared and
// swapped in place, so every list position and call site stays valid.
bool LoadSourceActIntIndicators(bool russian, bool low_res, std::string *error);

// True after the source-built indicator fields replaced the compiled ones.
bool SourceActIntIndicatorsActive();

// First difference between the source fields and the compiled indicators that
// were active before the swap, or "ok". The comparison is migration scaffolding
// and goes away with the compiled indicator block.
std::string SourceActIntIndicatorsParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_INDICATOR_SOURCE_H
