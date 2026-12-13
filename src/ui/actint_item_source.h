#ifndef VANGERS_UI_ACTINT_ITEM_SOURCE_H
#define VANGERS_UI_ACTINT_ITEM_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static invItem prototype fields (list order, id, name, class id,
// flags, slot type, shape, action, number index, comments, prompt, template,
// frame name, AVI ids and mech part data) from the generated source data in
// scripts/data/actint/items/<variant>.lua. Live item state, placed matrix
// items, parameter data, menu links, loaded frames and UVS pointers remain
// runtime state and are not replaced. The compiled prototypes are the fallback
// and the parity oracle: their static fields are compared and swapped in place
// before ActInt init, so every list position and call site stays valid.
bool LoadSourceActIntItems(bool russian, bool low_res, std::string *error);

// True after the source-built item fields replaced the compiled ones.
bool SourceActIntItemsActive();

// First difference between the source fields and the compiled items that were
// active before the swap, or "ok". The comparison is migration scaffolding and
// goes away with the compiled item block.
std::string SourceActIntItemsParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_ITEM_SOURCE_H
