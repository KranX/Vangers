#include "script/mod_manifest.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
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

bool ParseText(
	const std::string &text,
	vangers::script::ModManifest *manifest,
	vangers::script::ModManifestDiagnostic *diagnostic
) {
	std::istringstream input(text);
	const toml::value document = toml::parse(input, "test.toml");
	if (!document.is_table()) {
		return false;
	}
	return vangers::script::ParseModManifest(
		document.as_table(), "test.toml", manifest, diagnostic
	);
}

void ExpectError(
	const std::string &text,
	const std::string &code,
	const std::string &name
) {
	using namespace vangers::script;
	ModManifest manifest;
	ModManifestDiagnostic diagnostic;
	const bool parsed = ParseText(text, &manifest, &diagnostic);
	Check(!parsed, name);
	Check(diagnostic.code == code, name + " code", diagnostic.code);
}

} // namespace

int main() {
	using namespace vangers::script;

	Check(IsValidModName("turret"), "simple name");
	Check(IsValidModName("a1_b2"), "name with digits and underscore");
	Check(!IsValidModName("Turret"), "uppercase name rejected");
	Check(!IsValidModName("1turret"), "digit-first name rejected");
	Check(!IsValidModName("tur-ret"), "hyphen name rejected");
	Check(!IsValidModName(""), "empty name rejected");
	Check(IsValidModVersion("1.0.0"), "simple version");
	Check(IsValidModVersion("0.1.2"), "zero version");
	Check(!IsValidModVersion("1.0"), "two-component version rejected");
	Check(!IsValidModVersion("01.0.0"), "leading zero rejected");
	Check(!IsValidModVersion("1.0.0-beta"), "prerelease rejected");
	Check(ModVersionSatisfies("1.2.3", ">=", "1.2.0"), "version >=");
	Check(!ModVersionSatisfies("1.1.9", ">=", "1.2.0"), "version >= false");
	Check(ModVersionSatisfies("1.2.3", ">", "1.2.2"), "version >");
	Check(ModVersionSatisfies("1.2.3", "=", "1.2.3"), "version =");
	Check(ModVersionSatisfies("1.2.3", "<=", "1.2.3"), "version <=");
	Check(ModVersionSatisfies("1.2.3", "<", "1.2.4"), "version <");
	Check(ModVersionSatisfies("1.2.3", "", "9.9.9"), "any version");
	Check(!ModVersionSatisfies("1.2.3", "~", "1.2.3"), "unknown operator");
	Check(IsKnownModCapability("net.objects"), "known capability");
	Check(!IsKnownModCapability("net.entities"), "unknown capability");
	Check(IsCoreModCapability("events"), "core capability");
	Check(!IsCoreModCapability("net.objects"), "host capability is not core");

	{
		ModManifest manifest;
		ModManifestDiagnostic diagnostic;
		const bool parsed = ParseText(
			"schema = 2\n"
			"name = \"turret\"\n"
			"version = \"1.0.0\"\n"
			"api = 2\n",
			&manifest,
			&diagnostic
		);
		Check(parsed, "minimal schema 2 manifest", diagnostic.message);
		Check(manifest.schema == 2, "schema value");
		Check(manifest.name == "turret", "name value");
		Check(manifest.version == "1.0.0", "version value");
		Check(manifest.api == 2, "api value");
		Check(manifest.requires.empty(), "requires default");
		Check(manifest.dependencies.empty(), "dependencies default");
	}

	{
		ModManifest manifest;
		ModManifestDiagnostic diagnostic;
		const bool parsed = ParseText(
			"schema = 2\n"
			"name = \"turret\"\n"
			"version = \"1.0.0\"\n"
			"api = 2\n"
			"requires = [\"world.read\", \"content\", \"net.objects\"]\n"
			"dependencies = [\"shared >= 1.2.0\", \"base\"]\n",
			&manifest,
			&diagnostic
		);
		Check(parsed, "full schema 2 manifest", diagnostic.message);
		Check(
			(manifest.requires == std::vector<std::string>{"content", "net.objects", "world.read"}),
			"requires are sorted"
		);
		Check(manifest.dependencies.size() == 2, "dependency count");
		Check(manifest.dependencies[0].name == "base", "dependencies sorted by name");
		Check(manifest.dependencies[1].name == "shared", "dependency name");
		Check(manifest.dependencies[1].op == ">=", "dependency operator");
		Check(manifest.dependencies[1].version == "1.2.0", "dependency version");
	}

	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"entry = \"main.lua\"\n",
		"manifest_unknown_key",
		"unknown key"
	);
	ExpectError(
		"schema = 2\n"
		"version = \"1.0.0\"\n"
		"api = 2\n",
		"manifest_missing_key",
		"missing name"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"Turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n",
		"manifest_bad_name",
		"bad name"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"end\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n",
		"manifest_reserved_name",
		"reserved name"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0\"\n"
		"api = 2\n",
		"manifest_bad_version",
		"bad version"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 1\n",
		"manifest_schema_api_mismatch",
		"schema/api mismatch"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 3\n",
		"manifest_bad_api",
		"future api"
	);
	ExpectError(
		"schema = 1\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 1\n",
		"manifest_bad_schema",
		"legacy schema in schema 2 parser"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"requires = [\"events\"]\n",
		"manifest_core_capability",
		"core capability"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"requires = [\"net.entities\"]\n",
		"manifest_unknown_capability",
		"unknown capability"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"requires = [\"content\", \"content\"]\n",
		"manifest_duplicate_capability",
		"duplicate capability"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"dependencies = [\"shared ~ 1.0.0\"]\n",
		"manifest_bad_dependency",
		"bad dependency operator"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"dependencies = [\"shared\", \"shared >= 1.0.0\"]\n",
		"manifest_duplicate_dependency",
		"duplicate dependency"
	);
	ExpectError(
		"schema = 2\n"
		"name = \"turret\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"dependencies = [\"turret\"]\n",
		"manifest_self_dependency",
		"self dependency"
	);

	{
		const std::filesystem::path root =
			std::filesystem::temp_directory_path() / "vangers_mod_manifest_test";
		std::error_code ec;
		std::filesystem::remove_all(root, ec);
		std::filesystem::create_directories(root, ec);
		const std::filesystem::path valid_path = root / "valid.toml";
		{
			std::ofstream output(valid_path);
			output << "schema = 2\n"
					  "name = \"turret\"\n"
					  "version = \"1.0.0\"\n"
					  "api = 2\n";
		}
		ModManifest manifest;
		ModManifestDiagnostic diagnostic;
		Check(
			ParseModManifestFile(valid_path, &manifest, &diagnostic),
			"parse manifest file",
			diagnostic.message
		);
		Check(manifest.name == "turret", "file manifest name");

		const std::filesystem::path broken_path = root / "broken.toml";
		{
			std::ofstream output(broken_path);
			output << "schema = 2\n"
					  "name = \n";
		}
		Check(
			!ParseModManifestFile(broken_path, &manifest, &diagnostic),
			"broken manifest file fails"
		);
		Check(diagnostic.code == "manifest_parse", "broken manifest code", diagnostic.code);
		Check(!diagnostic.path.empty(), "broken manifest path");

		Check(
			!ParseModManifestFile(root / "missing.toml", &manifest, &diagnostic),
			"missing manifest file fails"
		);
		Check(diagnostic.code == "manifest_missing", "missing manifest code", diagnostic.code);
		std::filesystem::remove_all(root, ec);
	}

	return failures == 0 ? 0 : 1;
}
