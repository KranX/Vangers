#ifndef VANGERS_UI_EMBEDDED_SOURCE_H
#define VANGERS_UI_EMBEDDED_SOURCE_H

#include <string>

namespace vangers::ui {

// Reads a generated Lua source file whose only payload is a TOML long string
// (`return [=[...]=]`) without starting the Lua engine. Shared by the
// scripting-off layout fallback and the source-first ML content loader.
bool ReadEmbeddedTomlSource(const std::string &path, std::string *toml, std::string *error);

} // namespace vangers::ui

#endif // VANGERS_UI_EMBEDDED_SOURCE_H
