#ifndef VANGERS_UI_UI_CONTENT_H
#define VANGERS_UI_UI_CONTENT_H

#include <string>

namespace vangers::ui {

// Returns the path of a compiled UI resource from scripts/ui/content.toml.
// The manifest is optional: missing entries or a missing manifest fall back to
// the built-in path so old installations keep working during the migration.
std::string UiContentPath(const std::string &id, const std::string &fallback);

} // namespace vangers::ui

#endif
