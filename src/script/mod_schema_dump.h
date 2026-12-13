#ifndef VANGERS_SCRIPT_MOD_SCHEMA_DUMP_H
#define VANGERS_SCRIPT_MOD_SCHEMA_DUMP_H

#include "mod_schema.h"

#include <string>

namespace vangers::script {

// Stable TOML dump of a compiled schema. The input is normalized internally;
// callers do not have to sort it first.
std::string DumpModSchemaToml(const CompiledModSchema &schema);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_SCHEMA_DUMP_H
