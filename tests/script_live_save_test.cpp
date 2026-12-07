#include "script/live_save.h"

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

std::string StateWithBinary() {
	std::string state = "VSS1";
	state.push_back('\0');
	state += "payload\xff";
	return state;
}

void SetVersion(std::string &blob, std::uint32_t version) {
	for (int i = 0; i < 4; ++i) {
		blob[4 + i] = static_cast<char>((version >> (8 * i)) & 0xFFu);
	}
}

} // namespace

int main() {
	using namespace vangers::script;

	const std::string state = StateWithBinary();
	std::string blob;
	std::string error;
	Check(EncodeLiveSaveBlob(state, &blob, &error), "encode live save", error);
	Check(blob.size() == 12 + state.size(), "blob size");
	Check(blob.compare(0, 4, "VLS1") == 0, "blob magic");

	std::string decoded;
	Check(DecodeLiveSaveBlob(blob, &decoded, &error), "decode live save", error);
	Check(decoded == state, "decoded state matches");

	std::string version_one = blob;
	SetVersion(version_one, 1);
	Check(
		DecodeLiveSaveBlob(version_one, &decoded, &error),
		"decode v1 live save",
		error
	);
	Check(decoded == state, "v1 decoded state matches");

	std::string future = blob;
	SetVersion(future, 3);
	Check(!DecodeLiveSaveBlob(future, &decoded, &error), "future version fails");
	Check(
		error.find("unsupported") != std::string::npos,
		"future version message",
		error
	);

	std::string unknown = blob;
	unknown[0] = 'X';
	Check(!DecodeLiveSaveBlob(unknown, &decoded, &error), "unknown magic fails");

	error.clear();
	Check(!DecodeLiveSaveBlob(blob.substr(0, 8), &decoded, &error), "truncated header fails");
	error.clear();
	Check(
		!DecodeLiveSaveBlob(blob.substr(0, blob.size() - 1), &decoded, &error),
		"truncated payload fails"
	);
	error.clear();
	Check(
		!DecodeLiveSaveBlob(blob + "x", &decoded, &error),
		"trailing data fails"
	);

	// An oversized declared size is rejected before allocating.
	std::string oversized = blob;
	const std::uint32_t too_large = 0x7fffffffu;
	for (int i = 0; i < 4; ++i) {
		oversized[8 + i] = static_cast<char>((too_large >> (8 * i)) & 0xFFu);
	}
	error.clear();
	Check(!DecodeLiveSaveBlob(oversized, &decoded, &error), "oversized state fails");

	Check(
		!EncodeLiveSaveBlob(
			std::string(kMaxLiveSaveState + 1, 'x'),
			&blob,
			&error
		),
		"oversized encode fails"
	);

	return failures == 0 ? 0 : 1;
}
