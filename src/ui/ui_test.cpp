#include "ui_test.h"

#include "xgraph.h"

#include <SDL3/SDL.h>

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

extern int __internal_argc;
extern char **__internal_argv;
void XGR_MouseFnc(SDL_Event *p);

namespace vangers::ui {
namespace {

std::vector<std::string> Tokenize(const std::string &line) {
	std::vector<std::string> tokens;
	std::size_t index = 0;
	while (index < line.size()) {
		while (index < line.size() &&
			   std::isspace(static_cast<unsigned char>(line[index])) != 0) {
			++index;
		}
		if (index >= line.size()) {
			break;
		}
		std::string token;
		if (line[index] == '"') {
			++index;
			while (index < line.size() && line[index] != '"') {
				token.push_back(line[index++]);
			}
			if (index < line.size() && line[index] == '"') {
				++index;
			}
		} else {
			while (index < line.size() &&
				   std::isspace(static_cast<unsigned char>(line[index])) == 0) {
				token.push_back(line[index++]);
			}
		}
		tokens.push_back(std::move(token));
	}
	return tokens;
}

std::string ExpandPath(std::string path) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		return path;
	}
	const std::string marker = "${OUT}";
	std::size_t position = 0;
	while ((position = path.find(marker, position)) != std::string::npos) {
		path.replace(position, marker.size(), output);
		position += std::strlen(output);
	}
	return path;
}

bool ParseBool(const std::string &text, bool *value) {
	if (text == "true" || text == "1" || text == "on") {
		*value = true;
		return true;
	}
	if (text == "false" || text == "0" || text == "off") {
		*value = false;
		return true;
	}
	return false;
}

bool ApplyPayloadToken(
	script::UiActionPayload *payload,
	const std::string &token,
	std::string *error
) {
	const std::size_t equals = token.find('=');
	if (equals == std::string::npos) {
		*error = "payload token must be key=value: " + token;
		return false;
	}
	const std::string key = token.substr(0, equals);
	const std::string value = token.substr(equals + 1);
	try {
		if (key == "slot") {
			payload->has_slot = true;
			payload->slot = std::stoi(value);
		} else if (key == "index") {
			payload->has_index = true;
			payload->index = std::stoi(value);
		} else if (key == "delta") {
			payload->has_delta = true;
			payload->delta = std::stoi(value);
		} else if (key == "value") {
			payload->has_value = true;
			payload->value = std::stoi(value);
		} else if (key == "name") {
			payload->has_name = true;
			payload->name = value;
		} else if (key == "channel") {
			payload->has_channel = true;
			payload->channel = value;
		} else if (key == "has_save") {
			payload->has_has_save = true;
			if (!ParseBool(value, &payload->has_save)) {
				*error = "has_save must be true or false";
				return false;
			}
		} else if (key == "enabled") {
			payload->has_enabled = true;
			if (!ParseBool(value, &payload->enabled)) {
				*error = "enabled must be true or false";
				return false;
			}
		} else {
			*error = "unknown payload key: " + key;
			return false;
		}
	} catch (const std::exception &) {
		*error = "invalid integer payload for " + key;
		return false;
	}
	return true;
}

bool SaveScreenshot(const std::string &path, std::string *error) {
	const std::filesystem::path target(path);
	if (target.has_parent_path()) {
		std::error_code ec;
		std::filesystem::create_directories(target.parent_path(), ec);
	}
	// Read the deterministic 800x600 iscreen buffer directly. Reading the SDL
	// back buffer after presentation is driver-dependent and can return the
	// previous frame (or black), which makes golden images useless.
	constexpr int width = 800;
	constexpr int height = 600;
	SDL_Surface *surface =
		SDL_CreateSurface(width, height, SDL_PIXELFORMAT_XRGB8888);
	if (surface == nullptr) {
		if (error != nullptr) {
			*error = std::string("cannot create screenshot surface: ") +
				SDL_GetError();
		}
		return false;
	}
	unsigned char palette[768] = {};
	XGR_Obj.getpal(palette);
	auto *pixels = static_cast<std::uint32_t *>(surface->pixels);
	const int pitch = surface->pitch / static_cast<int>(sizeof(std::uint32_t));
	for (int y = 0; y < height; ++y) {
		const unsigned char *line = XGR_GetVideoLine(y);
		for (int x = 0; x < width; ++x) {
			const unsigned char index = line[x];
			// getpal returns the legacy 6-bit palette (0..63); scale it to
			// 8-bit so the BMP matches what XGR presents on screen.
			const unsigned char r = palette[index * 3] << 2;
			const unsigned char g = palette[index * 3 + 1] << 2;
			const unsigned char b = palette[index * 3 + 2] << 2;
			pixels[y * pitch + x] =
				(static_cast<std::uint32_t>(r) << 16) |
				(static_cast<std::uint32_t>(g) << 8) |
				static_cast<std::uint32_t>(b);
		}
	}
	const bool saved = SDL_SaveBMP(surface, path.c_str());
	SDL_DestroySurface(surface);
	if (!saved) {
		if (error != nullptr) {
			*error = std::string("cannot save screenshot '") + path + "': " +
				SDL_GetError();
		}
		return false;
	}
	return true;
}

bool WriteDump(const std::string &path, const std::string &text, std::string *error) {
	const std::filesystem::path target(path);
	if (target.has_parent_path()) {
		std::error_code ec;
		std::filesystem::create_directories(target.parent_path(), ec);
	}
	std::ofstream stream(path, std::ios::binary);
	if (!stream) {
		*error = "cannot write dump: " + path;
		return false;
	}
	stream << text;
	if (!stream) {
		*error = "cannot finish dump: " + path;
		return false;
	}
	return true;
}

std::string ScenarioPath() {
	for (int i = 1; i < __internal_argc; ++i) {
		const std::string argument = __internal_argv[i] != nullptr
			? __internal_argv[i]
			: "";
		const std::string prefix = "--ui-test=";
		if (argument.compare(0, prefix.size(), prefix) == 0) {
			return argument.substr(prefix.size());
		}
		if (argument == "--ui-test") {
			return "ui_test.txt";
		}
	}
	return {};
}

} // namespace

bool UiTestHarness::Enabled() const {
	return !ScenarioPath().empty();
}

bool UiTestHarness::Run(LayoutUiRenderer &renderer, std::string *error) {
	renderer.SetTestMode(true);
	const std::string scenario = ScenarioPath();
	std::ifstream stream(scenario, std::ios::binary);
	if (!stream) {
		if (error != nullptr) {
			*error = "cannot open UI scenario: " + scenario;
		}
		return false;
	}
	std::string line;
	int line_number = 0;
	while (std::getline(stream, line)) {
		++line_number;
		const std::size_t comment = line.find('#');
		if (comment != std::string::npos) {
			line.resize(comment);
		}
		const std::vector<std::string> tokens = Tokenize(line);
		if (tokens.empty()) {
			continue;
		}
		const std::string &command = tokens[0];
		if (command == "quit") {
			return true;
		}
		if (command == "wait") {
			int frames = 1;
			if (tokens.size() > 1) {
				try {
					frames = std::stoi(tokens[1]);
				} catch (const std::exception &) {
					frames = -1;
				}
			}
			if (frames < 0 || frames > 10000) {
				if (error != nullptr) {
					*error = "invalid wait at line " + std::to_string(line_number);
				}
				return false;
			}
			for (int frame = 0; frame < frames; ++frame) {
				renderer.FrameForTest();
			}
			continue;
		}
		if (command == "focus") {
			if (tokens.size() != 2) {
				if (error != nullptr) {
					*error = "focus requires one delta at line " +
						std::to_string(line_number);
				}
				return false;
			}
			try {
				renderer.FocusForTest(std::stoi(tokens[1]));
			} catch (const std::exception &) {
				if (error != nullptr) {
					*error = "invalid focus delta at line " +
						std::to_string(line_number);
				}
				return false;
			}
			continue;
		}
		if (command == "hover" || command == "click" || command == "rclick") {
			if (tokens.size() != 3) {
				if (error != nullptr) {
					*error = command + " requires x and y at line " +
						std::to_string(line_number);
				}
				return false;
			}
			try {
				const int x = std::stoi(tokens[1]);
				const int y = std::stoi(tokens[2]);
				if (command == "hover") {
					renderer.HoverForTest(x, y);
				} else if (command == "rclick") {
					renderer.RightClickForTest(x, y);
				} else {
					renderer.ClickForTest(x, y);
				}
			} catch (const std::exception &) {
				if (error != nullptr) {
					*error = "invalid " + command + " coordinates at line " +
						std::to_string(line_number);
				}
				return false;
			}
			renderer.FrameForTest();
			continue;
		}
		if (command == "mouseprobe") {
			if (tokens.size() != 3) {
				if (error != nullptr) {
					*error = "mouseprobe requires layout x and y at line " +
						std::to_string(line_number);
				}
				return false;
			}
			const int layout_x = std::stoi(tokens[1]);
			const int layout_y = std::stoi(tokens[2]);
			const float scale = XGR_Obj.get_is_scaled_renderer()
				? XGR_Obj.get_screen_scale_y()
				: 1.0f;
			const int presented = static_cast<int>(800.0f * scale + 0.5f);
			const int offset = (XGR_MAXX - presented) / 2;
			SDL_Event event{};
			event.type = SDL_EVENT_MOUSE_MOTION;
			event.motion.windowID = SDL_GetWindowID(XGR_Obj.get_window());
			event.motion.x = static_cast<float>(
				offset + static_cast<int>(layout_x * scale + 0.5f)
			);
			event.motion.y = static_cast<float>(
				static_cast<int>(layout_y * scale + 0.5f)
			);
			XGR_MouseFnc(&event);
			std::cout << "mouseprobe layout=" << layout_x << ',' << layout_y
				<< " window=" << event.motion.x << ',' << event.motion.y
				<< " pos=" << XGR_MouseObj.PosX + XGR_MouseObj.SpotX << ','
				<< XGR_MouseObj.PosY + XGR_MouseObj.SpotY << std::endl;
			continue;
		}
		if (command == "key") {
			if (tokens.size() != 2) {
				if (error != nullptr) {
					*error = "key requires one name at line " +
						std::to_string(line_number);
				}
				return false;
			}
			int scancode = -1;
			if (tokens[1] == "up") {
				scancode = SDL_SCANCODE_UP;
			} else if (tokens[1] == "down") {
				scancode = SDL_SCANCODE_DOWN;
			} else if (tokens[1] == "enter" || tokens[1] == "space") {
				scancode = SDL_SCANCODE_RETURN;
			} else if (tokens[1] == "escape") {
				scancode = SDL_SCANCODE_ESCAPE;
			} else {
				// Binding tests need ordinary keys too. SDL owns the canonical
				// name-to-scancode table, so accept any name it knows ("w",
				// "tab", "f1", ...) after the menu aliases above.
				const SDL_Scancode parsed =
					SDL_GetScancodeFromName(tokens[1].c_str());
				if (parsed != SDL_SCANCODE_UNKNOWN) {
					scancode = parsed;
				}
			}
			if (scancode < 0) {
				if (error != nullptr) {
					*error = "unknown key at line " + std::to_string(line_number) +
						": " + tokens[1];
				}
				return false;
			}
			renderer.KeyForTest(scancode);
			renderer.FrameForTest();
			continue;
		}
		if (command == "screenshot" || command == "dump") {
			if (tokens.size() != 2) {
				if (error != nullptr) {
					*error = command + " requires one path at line " +
						std::to_string(line_number);
				}
				return false;
			}
			const std::string path = ExpandPath(tokens[1]);
			if (command == "screenshot") {
				renderer.FrameForTest();
				if (!SaveScreenshot(path, error)) {
					return false;
				}
			} else if (!WriteDump(path, renderer.DumpForTest(), error)) {
				return false;
			}
			continue;
		}
		if (command == "activate") {
			if (tokens.size() < 2) {
				if (error != nullptr) {
					*error = "activate requires an action at line " +
						std::to_string(line_number);
				}
				return false;
			}
			script::UiActionPayload payload;
			std::string payload_error;
			for (std::size_t i = 2; i < tokens.size(); ++i) {
				if (!ApplyPayloadToken(&payload, tokens[i], &payload_error)) {
					if (error != nullptr) {
						*error = "line " + std::to_string(line_number) + ": " +
							payload_error;
					}
					return false;
				}
			}
			std::string session_command;
			if (!renderer.ActivateForTest(tokens[1], payload, &session_command, error)) {
				return false;
			}
			if (session_command.rfind("legacy:", 0) == 0) {
				if (error != nullptr) {
					*error = "legacy handoff is not supported in the harness: " +
						session_command;
				}
				return false;
			}
			continue;
		}
		if (error != nullptr) {
			*error = "unknown command at line " + std::to_string(line_number) +
				": " + command;
		}
		return false;
	}
	return true;
}

} // namespace vangers::ui
