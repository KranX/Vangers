#ifndef VANGERS_CORE_LEGACY_IMPORT_H
#define VANGERS_CORE_LEGACY_IMPORT_H

#include <string>
#include <string_view>

namespace vangers::core {

// Converts the literal `#define NAME VALUE` subset of legacy `.inc` files
// (names, numeric ids and quoted strings) into a deterministic Lua table.
// Function-like macros, expressions and include guards are ignored.
bool ImportLegacyDefines(
	std::string_view text,
	std::string *lua,
	std::string *error = nullptr
);

} // namespace vangers::core

#endif // VANGERS_CORE_LEGACY_IMPORT_H
