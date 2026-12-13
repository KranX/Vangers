#ifndef VANGERS_UI_ACTINT_PRM_SOURCE_H
#define VANGERS_UI_ACTINT_PRM_SOURCE_H

#include <string>

namespace vangers::ui {

// Replaces the compiled ActInt item/mech parameter tables (item_prm.inc and
// mech_prm.inc as loaded from the .uib) with the source-first content from
// scripts/data/actint/parameters.lua. The file is generated from the pinned
// actint/aci_low.scr sources and embedded as TOML, so it also works with
// scripting off. On failure the compiled tables stay untouched and the caller
// can keep running.
bool LoadSourceActIntParameters(std::string *error);

// True after the source-first tables replaced the compiled pData blocks. Used
// by the live harness dump to prove the source path is active.
bool SourceActIntParametersActive();

// Result of the field-by-field comparison between the source-built tables and
// the compiled pData that was active before the replacement. "ok" means the
// two sets match; any other value describes the first difference. The
// comparison is migration scaffolding and goes away with the compiled block.
std::string SourceActIntParametersParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_PRM_SOURCE_H
