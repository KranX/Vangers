#include "script/live_save.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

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
	Check(DecodeLiveSaveBlob(version_one, &decoded, &error), "decode v1 live save", error);
	Check(decoded == state, "v1 decoded state matches");

	std::string future = blob;
	SetVersion(future, 3);
	Check(!DecodeLiveSaveBlob(future, &decoded, &error), "future version fails");
	Check(error.find("unsupported") != std::string::npos, "future version message", error);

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
	Check(!DecodeLiveSaveBlob(blob + "x", &decoded, &error), "trailing data fails");

	// An oversized declared size is rejected before allocating.
	std::string oversized = blob;
	const std::uint32_t too_large = 0x7fffffffu;
	for (int i = 0; i < 4; ++i) {
		oversized[8 + i] = static_cast<char>((too_large >> (8 * i)) & 0xFFu);
	}
	error.clear();
	Check(!DecodeLiveSaveBlob(oversized, &decoded, &error), "oversized state fails");

	Check(
		!EncodeLiveSaveBlob(std::string(kMaxLiveSaveState + 1, 'x'), &blob, &error),
		"oversized encode fails"
	);

	// Type-aware footer: appended after the VLS1 blob and stripped before
	// decoding; legacy blobs have no footer.
	std::vector<std::string> packs{"alpha", "beta"};
	LiveSaveFooter footer;
	footer.sim_hash = 0x1122334455667788ull;
	footer.content_hash = 0x99aabbccddeeff00ull;
	footer.pack_count = static_cast<std::uint32_t>(packs.size());
	footer.pack_hash = PackListHash(packs);
	std::string footer_data;
	error.clear();
	Check(AppendLiveSaveFooter(footer, &footer_data, &error), "append footer", error);
	Check(footer_data.size() == kLiveSaveFooterSize, "footer size");
	Check(footer_data.compare(0, 4, "VSP1") == 0, "footer magic");

	std::string with_footer = blob + footer_data;
	bool present = false;
	LiveSaveFooter read_footer;
	error.clear();
	Check(ReadLiveSaveFooter(with_footer, &read_footer, &present, &error), "read footer", error);
	Check(present, "footer is detected");
	Check(read_footer.sim_hash == footer.sim_hash, "footer sim hash");
	Check(read_footer.content_hash == footer.content_hash, "footer content hash");
	Check(read_footer.pack_count == footer.pack_count, "footer pack count");
	Check(read_footer.pack_hash == footer.pack_hash, "footer pack hash");

	present = true;
	Check(ReadLiveSaveFooter(blob, &read_footer, &present, &error), "read legacy blob", error);
	Check(!present, "legacy blob has no footer");

	std::string bad_version = footer_data;
	bad_version[4] = 2;
	error.clear();
	Check(
		!ReadLiveSaveFooter(bad_version, &read_footer, &present, &error),
		"footer version is validated"
	);
	Check(error.find("unsupported") != std::string::npos, "footer version message", error);

	std::vector<std::string> reordered{"beta", "alpha"};
	Check(PackListHash(reordered) != PackListHash(packs), "pack hash is order sensitive");

	// Golden VLS1 v1 blob: decoded state is the legacy pre-shop layout.
	{
		const std::filesystem::path path =
			std::filesystem::path(TEST_DATA_DIR) / "compat" / "vls1_v1.bin";
		std::ifstream input(path, std::ios::binary);
		std::ostringstream buffer;
		buffer << input.rdbuf();
		const std::string fixture = buffer.str();
		Check(fixture.size() > 12, "read vls1 v1 golden");
		Check(
			fixture[4] == 1 && fixture[5] == 0 && fixture[6] == 0 && fixture[7] == 0,
			"vls1 v1 golden version"
		);
		std::string golden_state;
		error.clear();
		Check(
			DecodeLiveSaveBlob(fixture, &golden_state, &error),
			"decode vls1 v1 golden",
			error
		);
		Check(
			golden_state.find("VSS1") != std::string::npos,
			"vls1 v1 golden carries script state"
		);
		Check(
			golden_state.find("VRM1") != std::string::npos,
			"vls1 v1 golden carries replay metadata"
		);
	}

	return failures == 0 ? 0 : 1;
}
