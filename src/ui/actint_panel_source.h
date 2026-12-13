#ifndef VANGERS_UI_ACTINT_PANEL_SOURCE_H
#define VANGERS_UI_ACTINT_PANEL_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static InfoPanel fields (list, type, interface type, geometry,
// anchor, text offsets, size, max string count, background color, flags, font,
// spacing and optional BML/IBS names) from the generated source data in
// scripts/data/actint/info_panels/<variant>.lua. Text rows, the BML/IBS
// objects and the iScreen owner remain runtime state and are not replaced. The
// compiled panels are the fallback and the parity oracle: their static fields
// are compared and swapped in place before ActInt init, so list positions and
// every call site stay valid.
bool LoadSourceActIntPanels(bool russian, bool low_res, std::string *error);

// True after the source-built panel fields replaced the compiled ones.
bool SourceActIntPanelsActive();

// First difference between the source fields and the compiled panels that were
// active before the swap, or "ok". The comparison is migration scaffolding and
// goes away with the compiled panel block.
std::string SourceActIntPanelsParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_PANEL_SOURCE_H
