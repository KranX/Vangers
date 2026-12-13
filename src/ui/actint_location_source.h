#ifndef VANGERS_UI_ACTINT_LOCATION_SOURCE_H
#define VANGERS_UI_ACTINT_LOCATION_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the eight iScreen escave locations from the generated source data in
// scripts/data/actint/locations/<variant>.lua. The static aciLocationInfo fields
// (ids, localized names, map/palette/screen/sound paths, exclusion bitmap, save
// screen, world, location index bytes, object-id maps, map-data list and the
// gate/matrix shutter definitions) are compared and swapped in place before
// ActInt init. Resolved object pointers, loaded shutter pixels and the runtime
// shutter state remain runtime state.
bool LoadSourceActIntLocations(bool russian, bool low_res, std::string *error);

// True after the source-built location contents replaced the compiled ones.
bool SourceActIntLocationsActive();

// First difference between the source-built locations and the compiled ones
// that were active before the swap, or "ok". The comparison is migration
// scaffolding and goes away with the compiled location block.
std::string SourceActIntLocationsParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_LOCATION_SOURCE_H
