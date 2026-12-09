#ifndef VANGERS_UVS_LIVE_CONTENT_H
#define VANGERS_UVS_LIVE_CONTENT_H

#include <string>
#include <vector>

namespace vangers::uvs {

// Plain copy of a validated data-only item definition. It deliberately does not
// depend on the script-layer GameData so the live adapter can be tested with
// fake uvs tables.
struct LiveItemDefinition {
	std::string name;
	int type = 0;
	int steeler_full = 0;
	int steeler_empty = 0;
	int size = 0;
	int count = 0;
	int param1 = 0;
	int param2 = 0;
};

// Appends data-only item definitions to the live uvsItemTable after the legacy
// item.prm load. Base entries keep their indices; new entries are appended in
// source order. Invalid or duplicate definitions are skipped and reported.
// The table is left untouched when no definition can be appended.
bool AppendItemDefinitions(
	const std::vector<LiveItemDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_CONTENT_H
