#include "mod_tool.h"

#include "mod_hash.h"
#include "mod_manifest.h"
#include "mod_behavior.h"
#include "mod_schema.h"
#include "mod_schema_compile.h"
#include "mod_schema_dump.h"
#include "mod_schema_lua.h"
#include "type_registry.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace vangers::script {
namespace {

constexpr const char *kUsage =
	"usage:\n"
	"  vangers mod validate <path> [--no-behavior] [--format text|json]\n"
	"  vangers mod schema <path> [--format toml|json]\n"
	"  vangers mod contract <path> [--format toml|json]\n"
	"  vangers mod hash <path>\n"
	"  vangers mod list [--json]\n";

std::string DiagnosticText(
	const std::string &path,
	int line,
	const std::string &code,
	const std::string &message
) {
	std::ostringstream output;
	output << path;
	if (line > 0) {
		output << ':' << line;
	}
	if (!code.empty()) {
		output << ": " << code;
	}
	if (!message.empty()) {
		output << ": " << message;
	}
	return output.str();
}

std::string JsonQuote(std::string_view text) {
	std::string result;
	result.push_back('"');
	for (const unsigned char character : text) {
		switch (character) {
		case '\\':
			result += "\\\\";
			break;
		case '"':
			result += "\\\"";
			break;
		case '\n':
			result += "\\n";
			break;
		case '\r':
			result += "\\r";
			break;
		case '\t':
			result += "\\t";
			break;
		default:
			if (character < 0x20) {
				static const char *hex = "0123456789abcdef";
				result += "\\u00";
				result.push_back(hex[(character >> 4) & 0xf]);
				result.push_back(hex[character & 0xf]);
			} else {
				result.push_back(static_cast<char>(character));
			}
			break;
		}
	}
	result.push_back('"');
	return result;
}

std::string DependencyText(const ModDependency &dependency) {
	if (dependency.op.empty()) {
		return dependency.name;
	}
	return dependency.name + " " + dependency.op + " " + dependency.version;
}

struct LoadedMod {
	std::filesystem::path root;
	ModManifest manifest;
	CompiledModSchema schema;
};

bool LoadMod(const std::filesystem::path &root, LoadedMod *loaded, std::string *error) {
	if (loaded == nullptr) {
		if (error != nullptr) {
			*error = "mod output is null";
		}
		return false;
	}
	std::error_code ec;
	if (!std::filesystem::is_directory(root, ec)) {
		if (error != nullptr) {
			*error = "mod directory does not exist: " + root.generic_string();
		}
		return false;
	}
	const std::filesystem::path manifest_path = root / "mod.toml";
	if (!std::filesystem::is_regular_file(manifest_path, ec)) {
		if (error != nullptr) {
			*error = "missing mod.toml: " + manifest_path.generic_string();
		}
		return false;
	}
	ModManifest manifest;
	ModManifestDiagnostic diagnostic;
	if (!ParseModManifestFile(manifest_path, &manifest, &diagnostic)) {
		if (error != nullptr) {
			*error = DiagnosticText(
				diagnostic.path.empty() ? manifest_path.generic_string() : diagnostic.path,
				diagnostic.line,
				diagnostic.code,
				diagnostic.message
			);
		}
		return false;
	}

	const std::filesystem::path main_lua = root / "main.lua";
	const std::filesystem::path content_dir = root / "content";
	const bool has_main = std::filesystem::is_regular_file(main_lua, ec);
	const bool has_content = std::filesystem::is_directory(content_dir, ec);
	if (!has_main && !has_content) {
		if (error != nullptr) {
			*error = "mod " + manifest.name +
					 ": manifest_empty_mod: missing main.lua and content/";
		}
		return false;
	}
	if (has_content &&
		std::find(manifest.requires.begin(), manifest.requires.end(), "content") ==
			manifest.requires.end()) {
		if (error != nullptr) {
			*error = "mod " + manifest.name +
					 ": manifest_content_capability: content/ requires the 'content' capability";
		}
		return false;
	}
	if (std::filesystem::is_regular_file(content_dir / "types.toml", ec) ||
		std::filesystem::is_regular_file(content_dir / "modes.toml", ec)) {
		if (error != nullptr) {
			*error = "mod " + manifest.name +
					 ": manifest_legacy_mod_schema_file: content/types.toml and "
					 "content/modes.toml are legacy";
		}
		return false;
	}

	CompiledModSchema schema;
	schema.schema = manifest.schema;
	schema.name = manifest.name;
	schema.version = manifest.version;
	schema.api = manifest.api;
	schema.requires = manifest.requires;
	for (const ModDependency &dependency : manifest.dependencies) {
		schema.dependencies.push_back(DependencyText(dependency));
	}
	if (has_main) {
		std::string schema_error;
		if (!RunModSchemaSandbox(
				main_lua,
				manifest.name,
				manifest.version,
				manifest.api,
				manifest.requires,
				&schema,
				&schema_error,
				true
			)) {
			if (error != nullptr) {
				*error = schema_error;
			}
			return false;
		}
	} else {
		NormalizeModSchema(&schema);
		ModSchemaDiagnostic schema_diagnostic;
		if (!ValidateModSchema(schema, &schema_diagnostic)) {
			if (error != nullptr) {
				*error = "mod " + manifest.name + ": " + schema_diagnostic.code + ": " +
						 schema_diagnostic.message;
			}
			return false;
		}
	}

	TypeRegistry types;
	GameModeRegistry modes;
	std::string compile_error;
	if (!CompileModSchema(schema, &types, &modes, nullptr, &compile_error)) {
		if (error != nullptr) {
			*error = compile_error;
		}
		return false;
	}

	loaded->root = root;
	loaded->manifest = std::move(manifest);
	loaded->schema = std::move(schema);
	return true;
}

std::string ObjectTypeCount(std::size_t count) {
	return count == 1 ? "1 object type" : std::to_string(count) + " object types";
}

std::string ModeCount(std::size_t count) {
	return count == 1 ? "1 multiplayer_mode" : std::to_string(count) + " multiplayer_modes";
}

bool ParseFormat(
	const std::vector<std::string> &args,
	std::size_t *index,
	std::string *format,
	std::string *error
) {
	if (*index + 1 >= args.size()) {
		if (error != nullptr) {
			*error = "--format needs a value";
		}
		return false;
	}
	*format = args[++(*index)];
	return true;
}

int Usage(std::ostream &err, const std::string &message) {
	if (!message.empty()) {
		err << message << '\n';
	}
	err << kUsage;
	return 2;
}

int ValidateCommand(
	const std::filesystem::path &root,
	bool no_behavior,
	const std::string &format,
	std::ostream &out,
	std::ostream &err
) {
	LoadedMod loaded;
	std::string error;
	if (!LoadMod(root, &loaded, &error)) {
		err << error << '\n';
		return 1;
	}
	if (!no_behavior) {
		const std::filesystem::path main_lua = root / "main.lua";
		std::error_code ec;
		if (std::filesystem::is_regular_file(main_lua, ec)) {
			CompiledModBehavior behavior;
			if (!RunModBehaviorSandbox(main_lua, loaded.schema, &behavior, &error)) {
				err << error << '\n';
				return 1;
			}
		}
	}
	if (format == "json") {
		out << "{\"name\": " << JsonQuote(loaded.manifest.name)
			<< ", \"version\": " << JsonQuote(loaded.manifest.version)
			<< ", \"object_types\": " << loaded.schema.object_types.size()
			<< ", \"multiplayer_modes\": " << loaded.schema.modes.size() << "}\n";
	} else {
		out << loaded.manifest.name << ' ' << loaded.manifest.version << ": ok ("
			<< ObjectTypeCount(loaded.schema.object_types.size()) << ", "
			<< ModeCount(loaded.schema.modes.size()) << ")\n";
	}
	return 0;
}

int SchemaCommand(
	const std::filesystem::path &root,
	const std::string &format,
	std::ostream &out,
	std::ostream &err
) {
	LoadedMod loaded;
	std::string error;
	if (!LoadMod(root, &loaded, &error)) {
		err << error << '\n';
		return 1;
	}
	if (format == "json") {
		out << DumpModSchemaJson(loaded.schema);
	} else {
		out << DumpModSchemaToml(loaded.schema);
	}
	return 0;
}

int HashCommand(const std::filesystem::path &root, std::ostream &out, std::ostream &err) {
	LoadedMod loaded;
	std::string error;
	if (!LoadMod(root, &loaded, &error)) {
		err << error << '\n';
		return 1;
	}
	CompiledModBehavior behavior;
	const std::filesystem::path main_lua = root / "main.lua";
	std::error_code ec;
	const bool has_behavior = std::filesystem::is_regular_file(main_lua, ec);
	if (has_behavior &&
		!RunModBehaviorSandbox(main_lua, loaded.schema, &behavior, &error)) {
		err << error << '\n';
		return 1;
	}
	ModHashes hashes;
	if (!ComputeModHashes(
			loaded.root,
			loaded.manifest,
			loaded.schema,
			&hashes,
			&error,
			has_behavior ? &behavior : nullptr
		)) {
		err << error << '\n';
		return 1;
	}
	out << std::left << std::setw(12) << "name" << hashes.name << '\n';
	out << std::left << std::setw(12) << "version" << hashes.version << '\n';
	out << std::left << std::setw(12) << "package" << FormatHash(hashes.package_hash) << '\n';
	out << std::left << std::setw(12) << "manifest" << FormatHash(hashes.manifest_hash) << '\n';
	out << std::left << std::setw(12) << "mod_schema" << FormatHash(hashes.mod_schema_hash)
		<< '\n';
	out << std::left << std::setw(12) << "behavior" << FormatHash(hashes.behavior_hash) << '\n';
	out << std::left << std::setw(12) << "view" << FormatHash(hashes.view_hash) << '\n';
	return 0;
}

struct ListEntry {
	std::string name;
	std::string version;
	std::string status = "ok";
	std::string error;
};

int ListCommand(const std::filesystem::path &root, bool json, std::ostream &out, std::ostream &err) {
	std::error_code ec;
	if (!std::filesystem::is_directory(root, ec)) {
		err << "mods directory does not exist: " << root.generic_string() << '\n';
		return 1;
	}
	std::vector<std::filesystem::path> directories;
	for (std::filesystem::directory_iterator iterator(root, ec);
		 iterator != std::filesystem::directory_iterator();
		 iterator.increment(ec)) {
		if (ec) {
			err << "cannot scan " << root.generic_string() << ": " << ec.message() << '\n';
			return 1;
		}
		if (iterator->is_directory(ec)) {
			directories.push_back(iterator->path());
		}
	}
	std::sort(directories.begin(), directories.end());
	std::vector<ListEntry> entries;
	for (const std::filesystem::path &directory : directories) {
		if (!std::filesystem::is_regular_file(directory / "mod.toml", ec)) {
			continue;
		}
		ListEntry entry;
		ModManifest manifest;
		ModManifestDiagnostic diagnostic;
		if (ParseModManifestFile(directory / "mod.toml", &manifest, &diagnostic)) {
			entry.name = manifest.name;
			entry.version = manifest.version;
		} else {
			entry.name = directory.filename().generic_string();
			entry.status = "failed";
			entry.error = diagnostic.code;
		}
		entries.push_back(std::move(entry));
	}
	if (json) {
		out << "[";
		for (std::size_t index = 0; index < entries.size(); ++index) {
			if (index > 0) {
				out << ',';
			}
			out << "\n  {\"name\": " << JsonQuote(entries[index].name)
				<< ", \"version\": " << JsonQuote(entries[index].version)
				<< ", \"status\": " << JsonQuote(entries[index].status);
			if (!entries[index].error.empty()) {
				out << ", \"error\": " << JsonQuote(entries[index].error);
			}
			out << '}';
		}
		if (!entries.empty()) {
			out << '\n';
		}
		out << "]\n";
	} else {
		for (const ListEntry &entry : entries) {
			out << entry.name << ' ' << (entry.version.empty() ? "-" : entry.version) << ' '
				<< entry.status;
			if (!entry.error.empty()) {
				out << ": " << entry.error;
			}
			out << '\n';
		}
	}
	return 0;
}

} // namespace

int RunModTool(
	const std::vector<std::string> &args,
	std::ostream &out,
	std::ostream &err
) {
	if (args.empty()) {
		return Usage(err, "missing command");
	}
	std::size_t index = 0;
	if (args[index] == "mod") {
		++index;
	}
	if (index >= args.size()) {
		return Usage(err, "missing command");
	}
	const std::string command = args[index++];
	if (command == "list") {
		bool json = false;
		bool has_root = false;
		std::filesystem::path root = "mods";
		for (; index < args.size(); ++index) {
			if (args[index] == "--json") {
				json = true;
			} else if (!args[index].empty() && args[index][0] == '-') {
				return Usage(err, "unknown option: " + args[index]);
			} else if (!has_root) {
				root = args[index];
				has_root = true;
			} else {
				return Usage(err, "unexpected argument: " + args[index]);
			}
		}
		return ListCommand(root, json, out, err);
	}
	if (command != "validate" && command != "schema" && command != "contract" &&
		command != "hash") {
		return Usage(err, "unknown command: " + command);
	}
	if (index >= args.size() || args[index].empty() || args[index][0] == '-') {
		return Usage(err, "missing mod path");
	}
	const std::filesystem::path root = args[index++];
	bool no_behavior = false;
	std::string format = command == "schema" || command == "contract" ? "toml" : "text";
	for (; index < args.size(); ++index) {
		const std::string &argument = args[index];
		if (argument == "--no-behavior" && command == "validate") {
			no_behavior = true;
		} else if (argument == "--format" && command != "hash") {
			if (!ParseFormat(args, &index, &format, nullptr)) {
				return Usage(err, "--format needs a value");
			}
		} else if (!argument.empty() && argument[0] == '-') {
			return Usage(err, "unknown option: " + argument);
		} else {
			return Usage(err, "unexpected argument: " + argument);
		}
	}
	if (command == "validate") {
		if (format != "text" && format != "json") {
			return Usage(err, "unknown format: " + format);
		}
		return ValidateCommand(root, no_behavior, format, out, err);
	}
	if (command == "hash") {
		return HashCommand(root, out, err);
	}
	if (format != "toml" && format != "json") {
		return Usage(err, "unknown format: " + format);
	}
	return SchemaCommand(root, format, out, err);
}

} // namespace vangers::script
