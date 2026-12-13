#ifndef VANGERS_UI_ACTINT_WORLD_SOURCE_H
#define VANGERS_UI_ACTINT_WORLD_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static world map data (cell size, current IBS id, map name
// table, world-map geometry/flags, shape file names and offsets, and the world
// node ids/names/positions/letters/shapes/fonts/links) from the generated
// source data in scripts/data/actint/world/<variant>.lua. Runtime world ids,
// UVS ids, loaded shapes and the redraw buffer remain runtime state. The
// compiled world data is the fallback and the parity oracle: its static fields
// are compared and applied in place before ActInt init.
bool LoadSourceActIntWorld(bool russian, bool low_res, std::string *error);

// True after the source-built world fields replaced the compiled ones.
bool SourceActIntWorldActive();

// First difference between the source fields and the compiled world data that
// was active before the swap, or "ok". The comparison is migration scaffolding
// and goes away with the compiled world block.
std::string SourceActIntWorldParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_WORLD_SOURCE_H
