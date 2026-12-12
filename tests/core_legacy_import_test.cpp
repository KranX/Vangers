#include "core/legacy_import.h"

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

} // namespace

int main() {
	std::string output;
	std::string error;
	const std::string source = "// names\n"
							   "#define ITM01_NAME1 \"MacHOTine Gun\"\n"
							   "#define ITM01_NAME2 \"A\\\"B\\\\C\"\n"
							   "#define ITM01_ID 1\n"
							   "#define ITM02_ID 0x10\n"
							   "#define ITM03_ID -5 // trailing\n"
							   "#define MAX(a, b) ((a) > (b) ? (a) : (b))\n"
							   "#define SKIPPED some_identifier\n";
	Check(vangers::core::ImportLegacyDefines(source, &output, &error), "import defines", error);
	Check(output.find("ITM01_NAME1 = \"MacHOTine Gun\"") != std::string::npos, "string define");
	Check(output.find("ITM01_NAME2 = \"A\\\"B\\\\C\"") != std::string::npos, "escaped define");
	Check(output.find("ITM01_ID = 1") != std::string::npos, "int define");
	Check(output.find("ITM02_ID = 0x10") != std::string::npos, "hex define");
	Check(output.find("ITM03_ID = -5") != std::string::npos, "negative define");
	Check(output.find("MAX") == std::string::npos, "function macro skipped");
	Check(output.find("SKIPPED") == std::string::npos, "expression skipped");
	Check(
		output.find("return {") == 0 || output.find("return {") != std::string::npos, "lua table"
	);

	error.clear();
	Check(
		!vangers::core::ImportLegacyDefines("#define A 1\n#define A 2\n", &output, &error),
		"duplicate define fails"
	);
	Check(error.find("duplicate") != std::string::npos, "duplicate message", error);

	error.clear();
	Check(
		!vangers::core::ImportLegacyDefines("#define A \"unterminated\n", &output, &error),
		"unterminated string is ignored or fails"
	);

	error.clear();
	Check(vangers::core::ImportLegacyDefines("", &output, &error), "empty source");
	Check(output.find("return {") != std::string::npos, "empty lua table");

	return failures == 0 ? 0 : 1;
}
