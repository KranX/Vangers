#ifndef VANGERS_UI_ACTINT_SOURCE_MODE_H
#define VANGERS_UI_ACTINT_SOURCE_MODE_H

namespace vangers::ui {

// True when ActInt builds its object graph from the generated scripts/data TOML
// files instead of loading compiled .uib resources. The game always enables
// this mode; the flag remains explicit so the source loaders share one
// code path.
void SetActIntSourceOnlyMode(bool enabled);
bool ActIntSourceOnlyMode();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_SOURCE_MODE_H
