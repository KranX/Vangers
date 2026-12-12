#include "script/game_data.h"
#include "script/type_registry.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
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

std::uint32_t Next(std::uint32_t &state) {
	state = state * 1664525u + 1013904223u;
	return state;
}

std::string Mutate(std::string text, std::uint32_t &state) {
	const int edits = 1 + static_cast<int>(Next(state) % 4);
	for (int edit = 0; edit < edits && !text.empty(); ++edit) {
		const std::size_t index = Next(state) % text.size();
		text[index] = static_cast<char>(Next(state) & 0xFF);
	}
	if (Next(state) % 5 == 0) {
		text.resize(Next(state) % (text.size() + 1));
	}
	return text;
}

void WriteFile(const std::filesystem::path &path, const std::string &text) {
	std::ofstream output(path, std::ios::binary | std::ios::trunc);
	output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

} // namespace

int main() {
	using namespace vangers::script;

	const std::filesystem::path base_directory = std::filesystem::path(TEST_DATA_DIR) / "game_data";
	const std::filesystem::path fuzz_root =
		std::filesystem::temp_directory_path() /
		("vangers_pack_fuzz_" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	const std::filesystem::path mods = fuzz_root / "mods";
	const std::filesystem::path pack = mods / "fuzz";
	std::error_code ec;
	std::filesystem::create_directories(pack / "content", ec);
	Check(!ec, "create pack fuzz directory", ec.message());
	if (ec) {
		return 1;
	}

	const std::string valid_manifest = "name = \"fuzz\"\n"
									   "capabilities = [\"content\"]\n"
									   "content = [\"content/types.toml\"]\n";
	const std::string valid_content = "[[objects]]\n"
									  "name = \"fuzz:beacon\"\n"
									  "model = \"Bug\"\n"
									  "[[messages]]\n"
									  "name = \"fuzz:warning\"\n"
									  "type = 7\n"
									  "lines = [{ time = 60, color = 175, en = \"Warning\" }]\n"
									  "[[music]]\n"
									  "name = \"fuzz:theme\"\n"
									  "file = \"resource/music/fuzz.ogg\"\n";

	std::uint32_t state = 0x7E57F00Du;
	int applied = 0;
	int rejected = 0;
	constexpr int kIterations = 160;
	for (int iteration = 0; iteration < kIterations; ++iteration) {
		std::string manifest = valid_manifest;
		std::string content = valid_content;
		if (iteration != 0) {
			if (iteration % 2 == 0) {
				manifest = Mutate(std::move(manifest), state);
			} else {
				content = Mutate(std::move(content), state);
			}
		}
		WriteFile(pack / "mod.toml", manifest);
		WriteFile(pack / "content" / "types.toml", content);

		GameData data;
		std::string error;
		if (!data.LoadDirectory(base_directory.string(), &error)) {
			Check(false, "load fuzz base data", error);
			continue;
		}
		std::vector<std::string> warnings;
		const bool loaded = data.LoadContentPacks(mods.string(), &warnings, &error);
		Check(loaded, "fuzzed pack does not abort startup", error);
		if (!loaded) {
			continue;
		}

		if (warnings.empty()) {
			++applied;
			if (iteration == 0) {
				const vangers::script::TypeRecord *beacon =
					data.Types().Find(TypeCategory::Object, "fuzz:beacon");
				Check(
					beacon != nullptr && beacon->model == "Bug", "valid fuzz object model is parsed"
				);
			}
			// A valid mutated pack may drop sections, but it can never leak
			// more records than the template contains.
			Check(
				data.Types().Count(TypeCategory::Object) <= 1, "applied fuzz objects are bounded"
			);
			Check(data.ModMessages().size() <= 1, "applied fuzz messages are bounded");
		} else {
			++rejected;
			Check(
				data.ModItems().empty() && data.ModMechs().empty() && data.ModWorlds().empty() &&
					data.ModPassages().empty() && data.ModTowns().empty() &&
					data.ModSounds().empty() && data.ModEffects().empty() &&
					data.ModMessages().empty() && data.ModTabutaskOffers().empty(),
				"rejected fuzz pack leaves no definitions"
			);
			Check(
				data.Types().Count(TypeCategory::Object) == 0, "rejected fuzz pack leaves no types"
			);
			Check(data.FindMusic("fuzz:theme") == nullptr, "rejected fuzz pack leaves no music");
		}
	}
	Check(applied > 0, "fuzz exercises the applied path");
	Check(rejected > 0, "fuzz exercises the rejected path");

	std::filesystem::remove_all(fuzz_root, ec);
	return failures == 0 ? 0 : 1;
}
