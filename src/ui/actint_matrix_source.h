#ifndef VANGERS_UI_ACTINT_MATRIX_SOURCE_H
#define VANGERS_UI_ACTINT_MATRIX_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static invMatrix fields and cell grid (list, internal id, type,
// flags, size, screen geometry, anchor, max load, mech name, back BML name,
// AVI ids and the cell type/slot arrays) from the generated source data in
// scripts/data/actint/matrices/<variant>.lua. Placed items, parameter data and
// live UVS pointers remain runtime state and are not replaced. The compiled
// matrices are the fallback and the parity oracle: their static fields are
// compared and swapped in place before ActInt init, so every list position and
// call site stays valid.
bool LoadSourceActIntMatrices(bool russian, bool low_res, std::string *error);

// True after the source-built matrix fields replaced the compiled ones.
bool SourceActIntMatricesActive();

// First difference between the source fields and the compiled matrices that
// were active before the swap, or "ok". The comparison is migration scaffolding
// and goes away with the compiled matrix block.
std::string SourceActIntMatricesParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_MATRIX_SOURCE_H
