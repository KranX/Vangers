#ifndef VANGERS_UI_ACTINT_SURFACE_SOURCE_H
#define VANGERS_UI_ACTINT_SURFACE_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static surface data: BML background objects (id, flags, anchor
// and file name), IBS objects (id, font, name, indicator offsets and background
// object ids) and the ActInt color schemes from the generated source data in
// scripts/data/actint/surfaces/<variant>.lua. Loaded frames, XBM images, the
// resolved background pointers and runtime geometry remain runtime state. The
// compiled surfaces are the fallback and the parity oracle: their static
// fields are compared and applied in place before ActInt init.
bool LoadSourceActIntSurfaces(bool russian, bool low_res, std::string *error);

// True after the source-built surface fields replaced the compiled ones.
bool SourceActIntSurfacesActive();

// First difference between the source fields and the compiled surfaces that
// were active before the swap, or "ok". The comparison is migration scaffolding
// and goes away with the compiled surface block.
std::string SourceActIntSurfacesParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_SURFACE_SOURCE_H
