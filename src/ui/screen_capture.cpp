#include "screen_capture.h"

#include "xgraph.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace vangers::ui {

bool SaveScreenBmp(const std::string &path, std::string *error) {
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

bool SaveScreenIndexed(const std::string &path, std::string *error) {
	const std::filesystem::path target(path);
	if (target.has_parent_path()) {
		std::error_code ec;
		std::filesystem::create_directories(target.parent_path(), ec);
	}
	std::ofstream stream(path, std::ios::binary);
	if (!stream) {
		if (error != nullptr) {
			*error = "cannot write indexed screenshot: " + path;
		}
		return false;
	}
	constexpr int width = 800;
	constexpr int height = 600;
	for (int y = 0; y < height; ++y) {
		stream.write(
			reinterpret_cast<const char *>(XGR_GetVideoLine(y)),
			width
		);
	}
	if (!stream) {
		if (error != nullptr) {
			*error = "cannot finish indexed screenshot: " + path;
		}
		return false;
	}
	return true;
}

} // namespace vangers::ui
