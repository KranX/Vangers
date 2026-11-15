#include "settings/settings.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace vangers::settings;

class TemporaryDirectory {
  public:
	TemporaryDirectory() {
		const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
		path_ = std::filesystem::temp_directory_path() /
				("vangers-settings-test-" + std::to_string(stamp));
		std::filesystem::create_directories(path_);
	}

	~TemporaryDirectory() {
		std::error_code error;
		std::filesystem::remove_all(path_, error);
	}

	const std::filesystem::path &path() const {
		return path_;
	}

  private:
	std::filesystem::path path_;
};

bool check(bool condition, const std::string &message) {
	if (!condition)
		std::cerr << "FAIL: " << message << '\n';
	return condition;
}

std::string read_file(const std::filesystem::path &path) {
	std::ifstream input(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void write_file(const std::filesystem::path &path, const std::string &contents) {
	std::ofstream output(path, std::ios::binary | std::ios::trunc);
	output << contents;
}

void append_i32(std::vector<std::uint8_t> &bytes, std::int32_t value) {
	const std::uint32_t encoded = static_cast<std::uint32_t>(value);
	bytes.push_back(static_cast<std::uint8_t>(encoded));
	bytes.push_back(static_cast<std::uint8_t>(encoded >> 8));
	bytes.push_back(static_cast<std::uint8_t>(encoded >> 16));
	bytes.push_back(static_cast<std::uint8_t>(encoded >> 24));
}

void append_string(std::vector<std::uint8_t> &bytes, const std::string &value) {
	append_i32(bytes, static_cast<std::int32_t>(value.size()));
	bytes.insert(bytes.end(), value.begin(), value.end());
}

void write_bytes(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes) {
	std::ofstream output(path, std::ios::binary | std::ios::trunc);
	output.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
}

bool has_temporary_settings_file(const std::filesystem::path &settings_file) {
	const std::filesystem::path directory = settings_file.parent_path();
	std::error_code error;
	if (!std::filesystem::exists(directory, error) || error)
		return false;
	const std::string prefix = settings_file.filename().string() + ".tmp";
	for (const auto &entry : std::filesystem::directory_iterator(directory)) {
		const std::string filename = entry.path().filename().string();
		if (filename.compare(0, prefix.size(), prefix) == 0)
			return true;
	}
	return false;
}

std::vector<std::uint8_t> legacy_options() {
	std::vector<std::uint8_t> bytes;
	append_i32(bytes, 46);
	for (const int value : {0, 12, 26, 0, 13, 26, 0, 1, 3, 3})
		append_i32(bytes, value);
	append_string(bytes, "temporary-1");
	append_string(bytes, "temporary-2");
	append_string(bytes, "password");
	append_string(bytes, "Legacy player");
	append_i32(bytes, 1); // desktop resolution
	append_string(bytes, "legacy.example.test");
	append_i32(bytes, 1); // keep terrain
	append_i32(bytes, 0); // panning enabled
	append_i32(bytes, 1); // terrain destruction
	append_i32(bytes, 3); // duplicate color
	append_string(bytes, "Legacy player");
	append_i32(bytes, 0); // engine noise enabled
	append_i32(bytes, 0); // background sound enabled
	append_i32(bytes, 0); // obsolete joystick type
	append_i32(bytes, 0); // proxy disabled
	append_string(bytes, "192.1.1.1");
	append_string(bytes, "1080");
	append_string(bytes, "2198");
	append_string(bytes, "Legacy player");
	append_string(bytes, "password");
	append_i32(bytes, 1); // camera rotation
	append_i32(bytes, 1); // camera slope
	append_i32(bytes, 1); // camera zoom
	append_i32(bytes, 1); // fullscreen
	append_i32(bytes, 1); // repeated auto acceleration
	return bytes;
}

std::vector<std::uint8_t> legacy_controls() {
	std::vector<std::uint8_t> bytes;
	append_i32(bytes, 38);
	append_i32(bytes, 2);
	for (int control = 0; control < 38; ++control) {
		append_i32(bytes, control == 1 ? 4 : 0); // SDL_SCANCODE_A for turn left
		append_i32(bytes, 0);
	}
	return bytes;
}

SettingsPaths paths_for(const std::filesystem::path &directory) {
	return {
		directory / "settings.toml",
		directory / "options.dat",
		directory / "controls.dat",
	};
}

bool test_defaults_and_round_trip() {
	TemporaryDirectory directory;
	SettingsManager first(paths_for(directory.path()));
	const SettingsLoadResult first_result = first.load();
	if (!check(
			first_result.source == SettingsLoadSource::Defaults, "defaults source was not used"
		) ||
		!check(first_result.settings_file_written, "default settings were not written") ||
		!check(
			first.get().video.resolution == ResolutionMode::Desktop,
			"fresh installs no longer use the pre-settings desktop resolution"
		) ||
		!check(!first.get().video.ttf_text, "bitmap text must remain the default") ||
		!check(first.get().video.fps == 60, "fresh installs must default to 60 FPS"))
		return false;

	GameSettings &changed = first.get_mutable();
	changed.locale = "zz-test";
	changed.video.fullscreen = true;
	changed.video.ttf_text = true;
	changed.video.resolution = ResolutionMode::Desktop;
	changed.video.fps = 20;
	changed.audio.sound_volume = 17;
	changed.gameplay.camera_zoom_level = 1.25f;
	changed.network.player_name = "Tester";
	changed.input.keyboard.bindings["fire_all"] = {"space"};
	changed.input.controller.enabled = false;
	changed.input.controller.cursor_speed = 1.5f;
	changed.input.sdl_gamepad.bindings["fire_all"] = {"right_trigger", "south"};
	changed.input.sdl_gamepad.bindings["fire_weapon_1"] = {"right_shoulder"};
	if (!check(first.save(), "changed settings could not be saved"))
		return false;

	SettingsManager second(paths_for(directory.path()));
	const SettingsLoadResult second_result = second.load();
	const GameSettings &loaded = second.get();
	return check(second_result.source == SettingsLoadSource::Toml, "TOML source was not used") &&
		   check(loaded.locale == "zz-test", "locale ID was not restored") &&
		   check(loaded.video.fullscreen, "fullscreen was not restored") &&
		   check(loaded.video.ttf_text, "TTF selection was not restored") &&
		   check(
			   loaded.video.resolution == ResolutionMode::Desktop, "resolution was not restored"
		   ) &&
		   check(loaded.video.fps == 20, "saved 20 FPS was replaced by the new default") &&
		   check(loaded.audio.sound_volume == 17, "sound volume was not restored") &&
		   check(
			   loaded.gameplay.camera_zoom_level == 1.25f, "camera zoom level was not restored"
		   ) &&
		   check(loaded.network.player_name == "Tester", "player name was not restored") &&
		   check(
			   loaded.input.keyboard.bindings.at("fire_all") == BindingList{"space"},
			   "keyboard binding was not restored"
		   ) &&
		   check(!loaded.input.controller.enabled, "controller enabled state was not restored") &&
		   check(
			   loaded.input.controller.cursor_speed == 1.5f,
			   "controller cursor speed was not restored"
		   ) &&
		   check(
			   loaded.input.sdl_gamepad.bindings.at("fire_all") ==
				   BindingList{"right_trigger", "south"},
			   "gamepad bindings were not restored"
		   ) &&
		   check(
			   loaded.input.sdl_gamepad.bindings.at("fire_weapon_1") ==
				   BindingList{"right_shoulder"},
			   "non-default gamepad action was not restored"
		   );
}

bool test_missing_fps_uses_new_default() {
	for (const char *document : {
			 "format_version = 1\n",
			 "format_version = 1\n[video]\nfullscreen = false\n",
		 }) {
		TemporaryDirectory directory;
		const SettingsPaths paths = paths_for(directory.path());
		write_file(paths.settings_file, document);
		SettingsManager manager(paths);
		if (!check(manager.load().source == SettingsLoadSource::Toml, "TOML was not loaded") ||
			!check(manager.get().video.fps == 60, "missing FPS did not use the 60 FPS default") ||
			!check(manager.save(), "default FPS could not be saved"))
			return false;
		SettingsManager reloaded(paths);
		if (!check(
				reloaded.load().source == SettingsLoadSource::Toml, "saved TOML was not loaded"
			) ||
			!check(reloaded.get().video.fps == 60, "default FPS did not survive save and reload"))
			return false;
	}
	return true;
}

bool test_new_gamepad_defaults_extend_existing_settings() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	write_file(
		paths.settings_file,
		"format_version = 1\n\n"
		"[input.sdl_gamepad.bindings]\n"
		"open = [\"east\"]\n"
	);

	SettingsManager manager(paths);
	manager.load();
	const GameSettings &settings = manager.get();
	return check(
			   settings.input.sdl_gamepad.bindings.at("open") == BindingList{"east"},
			   "existing gamepad binding was replaced by a new default"
		   ) &&
		   check(
			   settings.input.sdl_gamepad.bindings.at("activate_kid") == BindingList{"west"},
			   "missing gamepad action did not receive its new default"
		   ) &&
		   check(
			   settings.input.sdl_gamepad.axes.at("roll").axis == "right_x",
			   "missing roll axis did not receive its new default"
		   ) &&
		   check(
			   settings.input.sdl_gamepad.axes.at("rig").axis == "right_y" &&
				   settings.input.sdl_gamepad.axes.at("rig").inverted,
			   "missing rig axis did not receive its new default"
		   );
}

bool test_restore_all_resets_bindings_without_controller_preferences() {
	GameSettings settings = default_settings();
	settings.input.keyboard.bindings["open"] = {"f12"};
	settings.input.keyboard.bindings["custom"] = {"space"};
	settings.input.sdl_gamepad.bindings["open"] = {"east"};
	settings.input.sdl_gamepad.bindings["custom"] = {"north"};
	settings.input.sdl_gamepad.axes["steering"] = {"right_x", true};
	settings.input.controller.enabled = false;
	settings.input.controller.cursor_speed = 1.75f;
	settings.input.controller.rumble = false;
	settings.input.sdl_gamepad.stick_deadzone = 0.27f;
	settings.input.sdl_gamepad.trigger_deadzone = 0.11f;

	reset_input_bindings_to_defaults(settings);
	const GameSettings defaults = default_settings();
	bool axes_match =
		settings.input.sdl_gamepad.axes.size() == defaults.input.sdl_gamepad.axes.size();
	for (const auto &[name, expected] : defaults.input.sdl_gamepad.axes) {
		const auto actual = settings.input.sdl_gamepad.axes.find(name);
		axes_match = axes_match && actual != settings.input.sdl_gamepad.axes.end() &&
					 actual->second.axis == expected.axis &&
					 actual->second.inverted == expected.inverted;
	}

	return check(
			   settings.input.keyboard.bindings == defaults.input.keyboard.bindings,
			   "Restore All did not restore every keyboard binding"
		   ) &&
		   check(
			   settings.input.sdl_gamepad.bindings == defaults.input.sdl_gamepad.bindings,
			   "Restore All did not restore every gamepad binding"
		   ) &&
		   check(axes_match, "Restore All did not restore gamepad axis bindings") &&
		   check(
			   !settings.input.controller.enabled, "Restore All changed controller enabled state"
		   ) &&
		   check(
			   settings.input.controller.cursor_speed == 1.75f,
			   "Restore All changed controller cursor speed"
		   ) &&
		   check(
			   !settings.input.controller.rumble, "Restore All changed controller rumble setting"
		   ) &&
		   check(
			   settings.input.sdl_gamepad.stick_deadzone == 0.27f,
			   "Restore All changed stick deadzone"
		   ) &&
		   check(
			   settings.input.sdl_gamepad.trigger_deadzone == 0.11f,
			   "Restore All changed trigger deadzone"
		   );
}

bool test_comments_unknown_keys_and_normalization() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	write_file(
		paths.settings_file,
		"# user comment\n"
		"format_version = 1\n"
		"custom_root = \"keep me\"\n\n"
		"[video]\n"
		"# FPS comment\n"
		"fps = 42\n"
		"fullscreen = true\n"
		"unknown_video = 123\n\n"
		"[audio]\n"
		"sound_volume = 999\n"
		"music_volume = -4\n\n"
		"[gameplay]\n"
		"camera_zoom_level = 9.0\n\n"
		"[network]\n"
		"port = \"invalid\"\n\n"
		"[input.controller]\n"
		"cursor_speed = -2.0\n"
	);

	SettingsManager manager(paths);
	manager.load();
	const GameSettings &settings = manager.get();
	if (!check(settings.video.fps == 60, "invalid FPS did not use the 60 FPS default") ||
		!check(settings.audio.sound_volume == 26, "sound volume was not clamped") ||
		!check(settings.audio.music_volume == 0, "music volume was not clamped") ||
		!check(settings.gameplay.camera_zoom_level == 1.5f, "camera zoom level was not clamped") ||
		!check(settings.network.port == 2197, "wrong port type did not use default") ||
		!check(
			settings.input.controller.cursor_speed == 1.0f, "cursor speed did not use default"
		) ||
		!check(manager.save(), "normalized settings could not be saved"))
		return false;

	const std::string saved = read_file(paths.settings_file);
	return check(saved.find("# user comment") != std::string::npos, "root comment was lost") &&
		   check(saved.find("# FPS comment") != std::string::npos, "key comment was lost") &&
		   check(
			   saved.find("custom_root = \"keep me\"") != std::string::npos,
			   "unknown root key was lost"
		   ) &&
		   check(
			   saved.find("unknown_video = 123") != std::string::npos, "unknown table key was lost"
		   ) &&
		   check(
			   !has_temporary_settings_file(paths.settings_file), "temporary settings file remained"
		   );
}

bool test_future_version_is_read_only() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	write_file(
		paths.settings_file,
		"format_version = 999\n"
		"future_key = \"must survive\"\n\n"
		"[video]\n"
		"fullscreen = true\n"
	);
	const std::string before = read_file(paths.settings_file);

	SettingsManager manager(paths);
	const SettingsLoadResult result = manager.load();
	const bool fullscreen_was_loaded = manager.get().video.fullscreen;
	manager.get_mutable().video.fullscreen = false;
	return check(result.source == SettingsLoadSource::Toml, "future file was not parsed") &&
		   check(result.read_only, "future file was not marked read-only") &&
		   check(fullscreen_was_loaded, "known future setting was not read") &&
		   check(!manager.save(), "future file was overwritten") &&
		   check(read_file(paths.settings_file) == before, "future file contents changed");
}

bool test_malformed_file_recovery() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	write_file(paths.settings_file, "format_version = [ this is not TOML\n");
	write_bytes(paths.legacy_options_file, legacy_options());

	SettingsManager manager(paths);
	const SettingsLoadResult result = manager.load();
	if (!check(
			result.source == SettingsLoadSource::RecoveredDefaults, "broken TOML was not recovered"
		) ||
		!check(result.settings_file_written, "replacement TOML was not written") ||
		!check(
			!manager.get().video.fullscreen,
			"malformed TOML incorrectly fell back to legacy options.dat"
		) ||
		!check(
			result.diagnostic.find("settings.toml") != std::string::npos,
			"parse location was not reported"
		))
		return false;

	bool backup_found = false;
	for (const auto &entry : std::filesystem::directory_iterator(directory.path())) {
		if (entry.path().filename().string().find("settings.toml.broken-") == 0)
			backup_found = true;
	}
	SettingsManager verify(paths);
	return check(backup_found, "broken TOML backup was not created") &&
		   check(
			   verify.load().source == SettingsLoadSource::Toml, "replacement TOML is not readable"
		   );
}

bool test_invalid_utf8_file_recovery() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	std::string invalid = "format_version = 1\n[network]\nplayer_name = \"bad";
	invalid.push_back(static_cast<char>(0xff));
	invalid += "name\"\n";
	write_file(paths.settings_file, invalid);

	SettingsManager manager(paths);
	const SettingsLoadResult result = manager.load();
	if (!check(
			result.source == SettingsLoadSource::RecoveredDefaults,
			"invalid UTF-8 TOML was not recovered"
		) ||
		!check(result.settings_file_written, "invalid UTF-8 TOML was not replaced"))
		return false;

	SettingsManager verify(paths);
	return check(
		verify.load().source == SettingsLoadSource::Toml,
		"replacement after invalid UTF-8 is not readable"
	);
}

bool test_old_version_is_upgraded() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	write_file(paths.settings_file, "format_version = 0\n[video]\nfps = 60\n");

	SettingsManager manager(paths);
	const SettingsLoadResult result = manager.load();
	const std::string saved = read_file(paths.settings_file);
	return check(result.source == SettingsLoadSource::Toml, "old TOML was not loaded") &&
		   check(result.settings_file_written, "old TOML was not upgraded") &&
		   check(manager.get().video.fps == 60, "old TOML value was not retained") &&
		   check(
			   saved.find("format_version = 1") != std::string::npos,
			   "format version was not updated"
		   );
}

bool test_legacy_migration_is_one_time_and_read_only() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	write_bytes(paths.legacy_options_file, legacy_options());
	write_bytes(paths.legacy_controls_file, legacy_controls());
	const std::string options_before = read_file(paths.legacy_options_file);
	const std::string controls_before = read_file(paths.legacy_controls_file);

	SettingsManager first(paths);
	const SettingsLoadResult result = first.load();
	if (!check(result.source == SettingsLoadSource::Legacy, "legacy source was not reported") ||
		!check(result.settings_file_written, "migrated TOML was not written") ||
		!check(first.get().video.fullscreen, "legacy fullscreen was not imported") ||
		!check(
			first.get().video.resolution == ResolutionMode::Desktop,
			"legacy resolution was not imported"
		) ||
		!check(
			first.get().network.player_name == "Legacy player", "legacy name was not imported"
		) ||
		!check(first.get().network.port == 2198, "legacy port was not imported") ||
		!check(
			first.get().input.keyboard.bindings.at("turn_left") == BindingList{"a"},
			"legacy control was not imported"
		) ||
		!check(
			read_file(paths.legacy_options_file) == options_before, "options.dat was modified"
		) ||
		!check(
			read_file(paths.legacy_controls_file) == controls_before, "controls.dat was modified"
		))
		return false;

	// Once TOML exists, even unusable legacy files must never be consulted again.
	write_file(paths.legacy_options_file, "not legacy settings");
	write_file(paths.legacy_controls_file, "not legacy controls");
	SettingsManager second(paths);
	return check(second.load().source == SettingsLoadSource::Toml, "TOML did not win over .dat") &&
		   check(second.get().video.fullscreen, "migrated TOML value was not retained") &&
		   check(
			   second.get().input.keyboard.bindings.at("turn_left") == BindingList{"a"},
			   "migrated TOML control was not retained"
		   );
}

bool test_failed_migration_write_retries_without_touching_legacy() {
	TemporaryDirectory directory;
	SettingsPaths paths = paths_for(directory.path());
	paths.settings_file = directory.path() / "missing-directory" / "settings.toml";
	write_bytes(paths.legacy_options_file, legacy_options());
	const std::string options_before = read_file(paths.legacy_options_file);

	SettingsManager first(paths);
	const SettingsLoadResult first_result = first.load();
	if (!check(first_result.source == SettingsLoadSource::Legacy, "legacy import did not run") ||
		!check(!first_result.settings_file_written, "migration unexpectedly wrote TOML") ||
		!check(first.get().video.fullscreen, "failed write discarded imported settings") ||
		!check(
			read_file(paths.legacy_options_file) == options_before, "failed write changed .dat"
		) ||
		!check(!std::filesystem::exists(paths.settings_file), "partial settings.toml remained") ||
		!check(
			!has_temporary_settings_file(paths.settings_file), "partial temporary file remained"
		))
		return false;

	SettingsManager second(paths);
	const SettingsLoadResult second_result = second.load();
	return check(
			   second_result.source == SettingsLoadSource::Legacy,
			   "failed migration was not retried"
		   ) &&
		   check(second.get().video.fullscreen, "retry did not import legacy settings");
}

bool test_partial_legacy_sources_use_defaults_for_missing_half() {
	TemporaryDirectory directory;
	SettingsPaths paths = paths_for(directory.path());
	write_bytes(paths.legacy_options_file, legacy_options());
	SettingsManager options_only(paths);
	if (!check(
			options_only.load().source == SettingsLoadSource::Legacy,
			"options-only migration was not used"
		) ||
		!check(
			options_only.get().input.keyboard.bindings.at("turn_left") == BindingList{"left"},
			"missing controls did not retain defaults"
		))
		return false;

	TemporaryDirectory controls_directory;
	paths = paths_for(controls_directory.path());
	write_bytes(paths.legacy_controls_file, legacy_controls());
	SettingsManager controls_only(paths);
	return check(
			   controls_only.load().source == SettingsLoadSource::Legacy,
			   "controls-only migration was not used"
		   ) &&
		   check(
			   controls_only.get().network.server == "v5.vangers.net",
			   "missing options did not retain defaults"
		   ) &&
		   check(
			   controls_only.get().input.keyboard.bindings.at("turn_left") == BindingList{"a"},
			   "controls-only binding was not imported"
		   );
}

bool test_concurrent_saves_use_independent_temporary_files() {
	TemporaryDirectory directory;
	const SettingsPaths paths = paths_for(directory.path());
	SettingsManager initial(paths);
	if (!check(initial.load().settings_file_written, "initial settings file was not created"))
		return false;

	constexpr int writer_count = 24;
	std::atomic<int> ready{0};
	std::atomic<int> failures{0};
	std::atomic<bool> start{false};
	std::vector<std::thread> writers;
	writers.reserve(writer_count);
	for (int writer_id = 0; writer_id < writer_count; ++writer_id) {
		writers.emplace_back([&, writer_id] {
			SettingsManager writer(paths);
			if (writer.load().source != SettingsLoadSource::Toml)
				failures.fetch_add(1, std::memory_order_relaxed);
			writer.get_mutable().network.player_name = "writer-" + std::to_string(writer_id);
			ready.fetch_add(1, std::memory_order_release);
			while (!start.load(std::memory_order_acquire))
				std::this_thread::yield();
			std::string diagnostic;
			if (!writer.save(&diagnostic))
				failures.fetch_add(1, std::memory_order_relaxed);
		});
	}
	while (ready.load(std::memory_order_acquire) != writer_count)
		std::this_thread::yield();
	start.store(true, std::memory_order_release);
	for (std::thread &writer : writers)
		writer.join();

	SettingsManager verify(paths);
	const SettingsLoadResult result = verify.load();
	return check(failures.load() == 0, "a concurrent settings save failed") &&
		   check(result.source == SettingsLoadSource::Toml, "concurrent saves damaged TOML") &&
		   check(
			   verify.get().network.player_name.find("writer-") == 0,
			   "concurrent save did not publish a complete document"
		   ) &&
		   check(
			   !has_temporary_settings_file(paths.settings_file),
			   "concurrent save left a temporary file"
		   );
}

bool test_filesystem_errors_are_nonfatal_and_retryable() {
	// A directory where a regular file is required fails deterministically on
	// every supported platform; path-length limits differ between filesystems.
	for (bool nonempty : {false, true}) {
		TemporaryDirectory settings_directory;
		const SettingsPaths paths = paths_for(settings_directory.path());
		std::filesystem::create_directory(paths.settings_file);
		const auto sentinel = paths.settings_file / "keep.txt";
		if (nonempty)
			write_file(sentinel, "keep this data");
		SettingsManager inaccessible_settings(paths);
		const SettingsLoadResult settings_result = inaccessible_settings.load();
		std::string save_diagnostic;
		if (!check(settings_result.read_only, "settings status error was not made read-only") ||
			!check(
				!inaccessible_settings.can_save(), "settings status error still permits saving"
			) ||
			!check(!settings_result.settings_file_written, "invalid settings path was written") ||
			!check(
				settings_result.source != SettingsLoadSource::Toml, "directory accepted as TOML"
			) ||
			!check(
				!settings_result.diagnostic.empty(), "settings status error has no diagnostic"
			) ||
			!check(
				!inaccessible_settings.save(&save_diagnostic),
				"settings status error unexpectedly allowed a save"
			) ||
			!check(!save_diagnostic.empty(), "read-only save has no diagnostic") ||
			!check(
				std::filesystem::is_directory(paths.settings_file), "settings directory replaced"
			) ||
			!check(
				!nonempty || read_file(sentinel) == "keep this data", "directory data changed"
			) ||
			!check(
				!has_temporary_settings_file(paths.settings_file), "failed load left a temporary"
			))
			return false;

		// Repair the fixture, not the original game data. A fresh manager/run
		// must load and save the repaired file instead of retaining read-only.
		if (nonempty)
			std::filesystem::remove(sentinel);
		std::filesystem::remove(paths.settings_file);
		write_file(paths.settings_file, "format_version = 1\n[video]\nfps = 60\n");
		SettingsManager retry(paths);
		const auto retried = retry.load();
		if (!check(retried.source == SettingsLoadSource::Toml, "repaired settings not loaded") ||
			!check(!retried.read_only && retry.can_save(), "repaired settings remain read-only") ||
			!check(retry.get().video.fps == 60, "repaired settings lost their value") ||
			!check(retry.save(), "repaired settings cannot be saved"))
			return false;
	}

	for (bool options : {false, true}) {
		TemporaryDirectory legacy_directory;
		const SettingsPaths paths = paths_for(legacy_directory.path());
		const auto &legacy_path = options ? paths.legacy_options_file : paths.legacy_controls_file;
		std::filesystem::create_directory(legacy_path);
		SettingsManager inaccessible_legacy(paths);
		const SettingsLoadResult legacy_result = inaccessible_legacy.load();
		if (!check(legacy_result.read_only, "legacy status error was not made read-only") ||
			!check(!inaccessible_legacy.can_save(), "legacy status error still permits saving") ||
			!check(!legacy_result.settings_file_written, "legacy error completed migration") ||
			!check(!legacy_result.diagnostic.empty(), "legacy status error has no diagnostic") ||
			!check(
				!std::filesystem::exists(paths.settings_file), "legacy error created settings.toml"
			) ||
			!check(std::filesystem::is_directory(legacy_path), "legacy directory was replaced"))
			return false;

		std::filesystem::remove(legacy_path);
		write_bytes(legacy_path, options ? legacy_options() : legacy_controls());
		const auto original = read_file(legacy_path);
		SettingsManager retry(paths);
		const auto retried = retry.load();
		if (!check(retried.source == SettingsLoadSource::Legacy, "legacy migration not retried") ||
			!check(retried.settings_file_written, "repaired migration did not write settings") ||
			!check(
				!retried.read_only && retry.can_save(), "repaired migration remains read-only"
			) ||
			!check(
				options ? retry.get().network.player_name == "Legacy player"
						: retry.get().input.keyboard.bindings.at("turn_left") == BindingList{"a"},
				"repaired legacy file was not imported"
			) ||
			!check(read_file(legacy_path) == original, "migration changed the legacy file"))
			return false;
	}
	return true;
}

bool test_non_finite_camera_zoom_resets_to_default() {
	for (const char *literal : {"inf", "-inf", "nan"}) {
		TemporaryDirectory directory;
		const SettingsPaths paths = paths_for(directory.path());
		write_file(
			paths.settings_file,
			std::string("format_version = 1\n\n[gameplay]\ncamera_zoom_level = ") + literal + "\n"
		);

		SettingsManager manager(paths);
		const SettingsLoadResult result = manager.load();
		if (!check(result.source == SettingsLoadSource::Toml, "TOML source was not used") ||
			!check(
				manager.get().gameplay.camera_zoom_level == 0.0f,
				"non-finite camera zoom level did not reset to default"
			))
			return false;
	}
	return true;
}

} // namespace

int main() {
	return test_defaults_and_round_trip() && test_missing_fps_uses_new_default() &&
				   test_new_gamepad_defaults_extend_existing_settings() &&
				   test_restore_all_resets_bindings_without_controller_preferences() &&
				   test_comments_unknown_keys_and_normalization() &&
				   test_non_finite_camera_zoom_resets_to_default() &&
				   test_future_version_is_read_only() && test_malformed_file_recovery() &&
				   test_invalid_utf8_file_recovery() && test_old_version_is_upgraded() &&
				   test_legacy_migration_is_one_time_and_read_only() &&
				   test_failed_migration_write_retries_without_touching_legacy() &&
				   test_partial_legacy_sources_use_defaults_for_missing_half() &&
				   test_concurrent_saves_use_independent_temporary_files() &&
				   test_filesystem_errors_are_nonfatal_and_retryable()
			   ? 0
			   : 1;
}
