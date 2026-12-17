#include "localization/catalog.h"

#include "temp_dir.h"
#include "test_check.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <sstream>
#include <stdexcept>
#include <toml.hpp>
#include <zlib.h>

using test::check;

namespace {
namespace fs = std::filesystem;
using namespace vangers::localization;
template<class F> void rejects(F &&action, const char *message) {
	try {
		action();
	} catch (const std::exception &) {
		return;
	}
	throw std::runtime_error(message);
}
void write(const fs::path &path, const std::string &value) {
	std::ofstream f(path, std::ios::binary);
	f << value;
	check(f.good(), "Unable to write locale fixture");
}
void check_japanese_prompts(const fs::path &root) {
	const Catalog ja(root, "ja");
	const auto parsed = toml::parse<toml::ordered_type_config>(root / "ja" / "strings.toml");
	check(parsed.contains("prompts"), "Japanese package is missing authored [prompts]");
	const auto &authored = parsed.at("prompts").as_table();
	std::ifstream script(root.parent_path() / "game.lst", std::ios::binary);
	int messages = 0;
	for (std::string line; std::getline(script, line);) {
		std::istringstream fields(line);
		std::string key;
		int rows;
		if (!(fields >> key >> rows) || key != "NumString")
			continue;
		for (int row = 0; row < rows; ++row) {
			const std::string prompt_key = std::to_string(messages) + "." + std::to_string(row);
			check(
				authored.count(prompt_key) > 0,
				"Japanese package relies on fallback instead of authoring game.lst prompt"
			);
			check(
				ja.text("prompt." + prompt_key) == authored.at(prompt_key).as_string(),
				"Japanese catalog prompt did not match authored strings.toml"
			);
		}
		++messages;
	}
	check(messages == 52, "Audit game.lst prompt coverage");
}
void conservation(const fs::path &root, const char *id, unsigned long expected, int group = 0) {
	Catalog c(root, id);
	const auto parsed = toml::parse<toml::ordered_type_config>(root / id / "strings.toml");
	std::map<std::string, std::string> sorted;
	for (const auto &[key, value] : parsed.at("strings").as_table(std::nothrow)) {
		(void)value;
		if (key.rfind("chat.", 0) == 0)
			continue;
		const bool description = key.rfind("descriptions.", 0) == 0;
		const int field = key.rfind("tutorial.", 0) == 0								 ? 7
						  : key.rfind("notification.", 0) == 0							 ? 6
						  : (key.rfind("compass.", 0) == 0 || key.rfind("uvs.", 0) == 0) ? 5
						  : key.rfind("items.", 0) == 0									 ? 1
						  : (key.rfind("world.", 0) == 0 || key.rfind("cycle.", 0) == 0) ? 2
						  : key.rfind("service.", 0) == 0								 ? 3
																						 : 0;
		if ((description ? 4 : field) != group)
			continue;
		sorted.emplace(key, c.text(key));
	}
	const std::size_t sizes[]{397, 219, 19, 2, 92, 36, 6, 25};
	check(sorted.size() == sizes[group], "Incomplete stock UI catalog");
	auto checksum = crc32(0, nullptr, 0);
	for (const auto &[key, value] : sorted) {
		checksum = crc32(checksum, (const Bytef *)key.c_str(), uInt(key.size() + 1));
		checksum = crc32(checksum, (const Bytef *)value.c_str(), uInt(value.size() + 1));
	}
	check(checksum == expected, "Stock UI wording changed unexpectedly");
	check(c.diagnostics().empty(), "Stock locale silently falls back");
}
} // namespace
int main(int argc, char **argv) {
	try {
		if (argc == 4 && std::string(argv[1]) == "--installed") {
			request_locale(argv[2]);
			// Read UTF-8 expectations as bytes, not through Windows' narrow argv
			// conversion, which depends on the host's active code page.
			std::ifstream expected_file(argv[3], std::ios::binary);
			check(expected_file.is_open(), "Cannot open expected catalog text fixture");
			const std::string expected{std::istreambuf_iterator<char>(expected_file), {}};
			check(!expected_file.bad(), "Cannot read expected catalog text fixture");
			check(catalog().text("menu.iSTR_NEW_GAME") == expected, "Installed catalog not loaded");
			return 0;
		}
		check(argc == 2, "Expected stock package directory");
		const fs::path root(argv[1]);
		check_japanese_prompts(root);
		// Based on the original macro tables (8af1017), with the EN terminology from #725.
		conservation(root, "en", 0x314096fb);
		conservation(root, "ru", 0xd3e862b5);
		conservation(root, "en", 0x5f07e8e8, 1);
		conservation(root, "ru", 0x59e0c209, 1);
		conservation(root, "en", 0xaae6d5ca, 2);
		conservation(root, "ru", 0xc509d86e, 2);
		// Descriptions are audited independently of the UI labels.
		conservation(root, "en", 0x0593dbd2, 4);
		conservation(root, "ru", 0x72105f64, 4);
		conservation(root, "ru", 0x126051b0, 5);
		conservation(root, "en", 0xe97f8473, 5);
		conservation(root, "ru", 0xa197fd66, 6);
		conservation(root, "en", 0x1a796bdd, 6);
		// Frozen from the iscreen/actint tutorial includes before extracting the keys.
		conservation(root, "ru", 0xe3ba5f0c, 7);
		conservation(root, "en", 0xdbe6f389, 7);
		check(
			format_task_complete("{reward}$ / {location}", "日本語", 123) == "123$ / 日本語",
			"Task fields cannot be reordered"
		);
		check(
			format_task_complete("{location} / {reward}", "{reward}", 5) == "{reward} / 5",
			"Task field value was interpreted as a template"
		);
		for (const auto *bad : {"{location}",
				 "{reward}",
				 "{unknown}{location}{reward}",
				 "{location}{location}{reward}",
				 "{location}{reward}}"})
			rejects([&] { format_task_complete(bad, "x", 0); }, "Invalid task template accepted");

		check(
			format_integer("Ресурс: %d %%", -17) == "Ресурс: -17 %",
			"Typed integer formatting corrupted text"
		);
		check(
			format_text("из %s", "Японский мир 😀") == "из Японский мир 😀",
			"Typed string formatting lost Unicode"
		);
		check(
			format_integer(std::string(20000, 'x') + "%d", 42).size() == 20002,
			"Long translation was truncated"
		);
		for (const auto *pattern : {"%n", "%s", "%d %d", "%0200000d", "%"})
			rejects([&] { format_integer(pattern, 1); }, "Unsafe template accepted");
		Catalog ru(root, "ru"), en(root, "en");
		check(
			ru.english_notification("notification.player_finished") ==
					en.text("notification.player_finished") &&
				ru.text("notification.player_finished") != en.text("notification.player_finished"),
			"HUD fallback lost the original English template"
		);
		check(
			format_text(ru.text("notification.player_finished"), "春日%s") ==
				"Торопись, механик!\n春日%s окончил игру!\nТы хочешь быть последним?",
			"Winner prompt changed stock Russian wording or reinterpreted the player name"
		);
		check(
			format_text(en.text("notification.player_left"), "春日") ==
				"春日 has departed from the\nChain of Worlds.",
			"Departure prompt changed the stock English wording or row break"
		);
		check(
			format_text(ru.text("notification.task_failed"), "-7") ==
					"Табутаск провален\nУдача -7" &&
				format_text(en.text("notification.task_success"), "+3") ==
					"TabuTask Complete\nLuck +3",
			"Tabutask prompts lost the stat change"
		);
		for (const auto *key :
			{"chat.legacy_name", "chat.legacy_message", "chat.recipient_unavailable"})
			check(
				!ru.text(key).empty() && !en.text(key).empty(), "Missing chat compatibility notice"
			);
		check(
			ru.description_style() == DescriptionStyle::CompactCentered &&
				en.description_style() == DescriptionStyle::RegularTop,
			"Description presentation lost package metadata"
		);
		check(
			en.description_style("descriptions.item.33") == DescriptionStyle::RegularCentered,
			"Authored centered block lost its per-description override"
		);
		check(ru.legacy_russian() && !en.legacy_russian(), "Wrong legacy-resource adapter");
		check(ru.text("actint.aciSTR_PRICE") == "Цена: ", "Russian UTF-8 catalog corrupted");
		const auto *stable = ru.text("actint.aciSTR_PRICE").c_str();
		check(
			stable == ru.text("actint.aciSTR_PRICE").c_str(),
			"Lookup invalidated borrowed UI storage"
		);
		check(!ru.resource_is_utf8("history.prelude"), "Legacy history lost its explicit encoding");
		check(ru.resource("diagen") == "diagen.text", "Russian archive changed");
		check(en.resource("diagen") == "diagen_eng.text", "English archive changed");
		for (const auto *id : {"", "../ru", "ru/en", "ru\\en", "EN", "ru:", "-ru", "ru-"})
			rejects([&] { Catalog bad(root, id); }, "Unsafe locale ID accepted");
		rejects([&] { ru.text("not.a.key"); }, "Unknown source key silently accepted");
		rejects([&] { ru.resource("not.a.resource"); }, "Unknown resource key silently accepted");
		TempDir dir;
		const auto &temporary = dir.path;
		fs::create_directories(temporary / "en");
		fs::copy_file(root / "en" / "manifest.toml", temporary / "en" / "manifest.toml");
		fs::copy_file(root / "en" / "strings.toml", temporary / "en" / "strings.toml");
		fs::create_directories(temporary / "zz-test");
		const auto manifest = temporary / "zz-test" / "manifest.toml";
		const auto strings = temporary / "zz-test" / "strings.toml";
		write(
			manifest,
			"[resources]\ndiagen = 'locales/zz-test/dialogue.text'\n\"history.prelude\" = "
			"'locales/zz-test/prelude.txt'\n"
		);
		write(
			strings, "[strings]\n\"menu.iSTR_NEW_GAME\" = '日本 😀 A very long translated label'\n"
		);
		Catalog custom(temporary, "zz-test");
		check(
			custom.text("menu.iSTR_NEW_GAME").find("日本 😀") == 0,
			"New locale was reduced to the RU/EN alphabet"
		);
		check(
			custom.text("actint.aciSTR_PRICE") == en.text("actint.aciSTR_PRICE"),
			"Missing key failed to use English"
		);
		check(
			custom.text("items.ITM41_COMMENTS") == en.text("items.ITM41_COMMENTS"),
			"Missing item comment did not fall back as a complete semantic unit"
		);
		check(
			custom.text("descriptions.item.27") == en.text("descriptions.item.27") &&
				custom.description_style() == en.description_style(),
			"Third-locale description did not inherit English text/presentation"
		);
		check(
			custom.resource("iscreen.binary") == en.resource("iscreen.binary"),
			"Missing resource failed to use English"
		);
		check(custom.resource_is_utf8("history.prelude"), "New text did not default to UTF-8");
		check(
			!custom.resource_is_utf8("history.genesis"), "Fallback text lost the fallback encoding"
		);
		const auto count = custom.diagnostics().size();
		for (int i = 0; i < 100; ++i)
			(void)custom.text("actint.aciSTR_PRICE");
		check(
			count > 0 && custom.diagnostics().size() == count,
			"Fallback reports spam on every frame"
		);
		Catalog missing(temporary, "missing");
		check(
			missing.text("menu.iSTR_NEW_GAME") == en.text("menu.iSTR_NEW_GAME"),
			"Missing package did not fall back"
		);
		write(strings, "[strings]\n\"items.ITM01_PARAMS\" = '%s'\n");
		rejects(
			[&] { Catalog c(temporary, "zz-test"); },
			"Translation changed the template argument type"
		);
		for (const auto *pattern : {"no name", "%s %s", "%d", "%s\\fpage"}) {
			write(
				strings,
				std::string("[strings]\n\"notification.player_left\" = \"") + pattern + "\"\n"
			);
			rejects(
				[&] { Catalog invalid(temporary, "zz-test"); },
				"HUD template accepted an invalid argument or page break"
			);
		}
		for (const auto *pattern :
			{"{location}", "{unknown}{location}{reward}", "{location}{reward}{reward}"}) {
			write(strings, std::string("[strings]\n\"uvs.task_complete\" = '") + pattern + "'\n");
			rejects(
				[&] { Catalog invalid(temporary, "zz-test"); },
				"Invalid translated task template accepted"
			);
		}
		for (const auto *separator : {"\\n", "\\u2028", "\\u2029"}) {
			write(
				strings,
				std::string("[strings]\n\"compass.CmpPodish\" = \"bad") + separator + "caption\"\n"
			);
			rejects(
				[&] { Catalog invalid(temporary, "zz-test"); }, "Multiline compass caption accepted"
			);
		}

		write(strings, "[strings]\n\"not.a.key\" = 'typo'\n");
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Translation typo accepted");
		write(strings, "[strings]\n\"menu.iSTR_NEW_GAME\" = 42\n");
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Non-string translation accepted");
		write(strings, "[strings]\n\"menu.iSTR_NEW_GAME\" = \"\\u0000\"\n");
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Embedded NUL accepted");
		write(strings, "[strings]\n\"\" = 'empty key'\n");
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Empty stable key accepted");
		for (const auto *invalid : {"'1.' = 'a'",
				 "'0.0' = ''",
				 "'1.2' = \"a\\nb\"",
				 "'01.2' = 'a'",
				 "'1.02' = 'b'",
				 "'1.2' = \"a\\u2028b\""}) {
			write(strings, std::string("[strings]\n[prompts]\n") + invalid);
			rejects([&] { Catalog c(temporary, "zz-test"); }, "Invalid script prompt accepted");
		}
		write(
			strings, "[strings]\n\"menu.iSTR_NEW_GAME\" = \"" + std::string(1, char(0xff)) + "\"\n"
		);
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Invalid UTF-8 accepted");
		write(strings, "[strings]\n");
		for (const auto *path : {"../outside",
				 "/outside",
				 "/",
				 "//server/share",
				 "C:/outside",
				 "C:relative",
				 "folder\\file"}) {
			for (const auto *prefix : {"", "@package:"}) {
				write(manifest, std::string("[resources]\ndiagen = '") + prefix + path + "'\n");
				rejects([&] { Catalog c(temporary, "zz-test"); }, "Unsafe resource path accepted");
			}
		}
		write(manifest, "[resources]\ndiagen = '@package:'\n");
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Empty package-relative path accepted");
		write(strings, "[strings]\n");
		write(manifest, "description_style = 'compact-centered'\n[resources]\n");
		check(
			Catalog(temporary, "zz-test").description_style() == DescriptionStyle::CompactCentered,
			"Non-RU package cannot select centered presentation"
		);
		write(manifest, "description_style = 'shrink-and-scroll'\n[resources]\n");
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Invalid description style accepted");
		write(manifest, "[resources]\n[description_styles]\n'descriptions.typo' = 'regular-top'\n");
		rejects([&] { Catalog c(temporary, "zz-test"); }, "Unknown description style key accepted");
		// English [prompts] must load for en, missing fallback, and English-based
		// locales without leaking into [strings] validation or Russian legacy_language.
		{
			std::ifstream in(temporary / "en" / "strings.toml", std::ios::binary);
			std::string en_toml(
				(std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
			);
			if (const auto existing = en_toml.find("\n[prompts]"); existing != std::string::npos)
				en_toml.erase(existing);
			en_toml += "\n[prompts]\n'0.0' = 'English override 0'\n'0.1' = 'English override 1'\n";
			write(temporary / "en" / "strings.toml", en_toml);
		}
		{
			Catalog en_prompts(temporary, "en");
			check(
				en_prompts.find_text("prompt.0.0") &&
					*en_prompts.find_text("prompt.0.0") == "English override 0",
				"English catalog ignored [prompts]"
			);
			Catalog missing_prompts(temporary, "missing");
			check(
				missing_prompts.find_text("prompt.0.0") &&
					*missing_prompts.find_text("prompt.0.0") == "English override 0",
				"Missing locale fallback ignored English [prompts]"
			);
			write(manifest, "[resources]\n");
			write(strings, "[strings]\n[prompts]\n'0.1' = 'Local override 1'\n");
			Catalog local_prompts(temporary, "zz-test");
			check(
				local_prompts.find_text("prompt.0.0") &&
					*local_prompts.find_text("prompt.0.0") == "English override 0" &&
					local_prompts.find_text("prompt.0.1") &&
					*local_prompts.find_text("prompt.0.1") == "Local override 1",
				"Locale did not inherit/override English [prompts]"
			);
			for (const auto &diag : local_prompts.diagnostics())
				check(
					diag.find("prompt.0.") == std::string::npos,
					"English [prompts] leaked into [strings] diagnostics"
				);
			write(manifest, "legacy_language = 'ru'\n[resources]\n");
			Catalog ru_prompts(temporary, "zz-test");
			check(
				!ru_prompts.find_text("prompt.0.0") && ru_prompts.find_text("prompt.0.1") &&
					*ru_prompts.find_text("prompt.0.1") == "Local override 1",
				"Russian legacy_language inherited English [prompts]"
			);
		}
		request_locale("ru");
		check(resolve("@l10n:actint.aciSTR_PRICE") == "Цена: ", "Keyed script text not resolved");
		check(
			resolve("literal 日本 @l10n:unchanged") == "literal 日本 @l10n:unchanged",
			"Literal text was rewritten"
		);
		std::cout
			<< "Locale catalogs, wording conservation, Unicode, resources and fallback passed\n";
		return 0;
	} catch (const std::exception &error) {
		std::cerr << error.what() << '\n';
		return 1;
	}
}
