#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

bool Run(
	vangers::script::ScriptEngine &engine,
	const std::string &chunk,
	const std::string &name,
	std::string *error
) {
	if (!engine.LoadString(chunk, name, error)) {
		Check(false, name, *error);
		return false;
	}
	return true;
}

bool LoadSchema(vangers::script::ScriptEngine &engine, std::string *error) {
	vangers::script::ScriptHost host(engine, TEST_SCRIPTS_DIR);
	return host.Load("core/save_schema.lua", error);
}

} // namespace

int main() {
	using namespace vangers::script;

	const std::string migrations =
		"vangers.save.migrate('inventory', 1, function(data) "
		"return { count = data.count, name = data.name or 'legacy' } end); "
		"vangers.save.migrate('inventory', 2, function(data) "
		"return { count = data.count + 1, name = data.name } end); ";

	ScriptEngine writer;
	std::string error;
	Check(writer.Initialize(&error), "initialize writer", error);
	Check(LoadSchema(writer, &error), "load schema script", error);
	Check(
		Run(
			writer,
			"vangers.save.schema('inventory', 1); " + migrations +
				"vangers.save.set_versioned('inventory', 1, { count = 4 })",
			"write versioned state",
			&error
		),
		"write versioned state",
		error
	);

	std::string saved_state;
	Check(writer.SaveState(&saved_state, &error), "save versioned state", error);
	Check(!saved_state.empty(), "versioned state is not empty");

	ScriptEngine reader;
	Check(reader.Initialize(&error), "initialize reader", error);
	Check(LoadSchema(reader, &error), "load reader schema script", error);
	Check(
		Run(
			reader,
			"vangers.save.schema('inventory', 3); " + migrations,
			"register reader schema",
			&error
		),
		"register reader schema",
		error
	);
	Check(reader.LoadState(saved_state, &error), "load versioned state", error);
	Check(
		Run(
			reader,
			"local data, version = vangers.save.get_versioned('inventory', 3); "
			"assert(version == 3, version); "
			"assert(data.count == 5, data.count); "
			"assert(data.name == 'legacy', data.name)",
			"migrate inventory",
			&error
		),
		"migrations run in order",
		error
	);

	ScriptEngine missing;
	Check(missing.Initialize(&error), "initialize missing-migration engine", error);
	Check(LoadSchema(missing, &error), "load missing schema script", error);
	Check(
		Run(
			missing,
			"vangers.save.schema('inventory', 3); "
			"vangers.save.migrate('inventory', 1, function(data) return data end)",
			"register partial schema",
			&error
		),
		"register partial schema",
		error
	);
	Check(missing.LoadState(saved_state, &error), "load partial state", error);
	Check(
		Run(
			missing,
			"local ok, message = pcall(vangers.save.get_versioned, 'inventory', 3); "
			"assert(not ok, 'missing migration must fail'); "
			"assert(tostring(message):find('no migration') ~= nil, tostring(message))",
			"missing migration",
			&error
		),
		"missing migration is reported",
		error
	);

	Check(
		Run(
			reader,
			"assert(vangers.save.version('inventory') == 1, 'stored version'); "
			"assert(vangers.save.schema('downgrade', 2) == 2, 'schema set'); "
			"local ok = pcall(vangers.save.schema, 'downgrade', 1); "
			"assert(not ok, 'downgrade must fail'); "
			"vangers.save.set('raw', 7); "
			"local raw, raw_version = vangers.save.get_versioned('raw', 1); "
			"assert(raw == 7 and raw_version == 1, 'legacy raw value'); "
			"local absent, absent_version = "
			"vangers.save.get_versioned('absent', 1, 'fallback'); "
			"assert(absent == 'fallback' and absent_version == nil, 'fallback'); "
			"vangers.save.set_versioned('newer', 5, { x = 1 }); "
			"local newer_ok = pcall(vangers.save.get_versioned, 'newer', 3); "
			"assert(not newer_ok, 'newer version must fail')",
			"schema edge cases",
			&error
		),
		"schema edge cases",
		error
	);

	writer.Shutdown();
	reader.Shutdown();
	missing.Shutdown();
	return failures == 0 ? 0 : 1;
}
