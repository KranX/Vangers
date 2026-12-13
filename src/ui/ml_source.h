#ifndef VANGERS_UI_ML_SOURCE_H
#define VANGERS_UI_ML_SOURCE_H

#include <string>

namespace vangers::ui {

// Replaces the compiled ActInt ML datasets with the source-first content from
// scripts/data/ml/escaves.lua. The file is generated from the pinned
// actint/aci_ml.scr + ml_data*.inc sources and embedded as TOML, so it also
// works with scripting off. On failure the existing (compiled) datasets stay
// untouched and the caller can keep running.
bool LoadSourceMlDatasets(std::string *error);

// True after the source-first datasets replaced the compiled ML block. Used by
// the live harness dump to prove the source path is active.
bool SourceMlDatasetsActive();

// Result of the field-by-field comparison between the source-built datasets and
// the compiled ml_data_set block that was active before the replacement. "ok"
// means the two graphs match; any other value describes the first difference.
// The comparison is migration scaffolding and goes away with the compiled block.
std::string SourceMlParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ML_SOURCE_H
