#pragma once

#include "global.h"
#include "iscreen/hfont.h"
#include "test_check.h"

#include <filesystem>
#include <fstream>

namespace test {
inline void init_video() {
	std::filesystem::create_directories("resource/actint/hd");
	auto *background = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGB24);
	const bool saved =
		background && SDL_SaveBMP(background, "resource/actint/hd/hd_background.bmp");
	SDL_DestroySurface(background);
	check(saved, "Cannot create background fixture");
	SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
	XGR_Init(0);
}

// The loaders consume little-endian words even on hosts with a different byte order.
inline void word(std::ofstream &out, int value) {
	out.put(char(value));
	out.put(char(value >> 8));
}

template<class Pixel>
void write_height_font(const std::filesystem::path &path, int w, int h, Pixel pixel) {
	std::filesystem::create_directories(path.parent_path());
	std::ofstream out(path, std::ios::binary);
	out.write("HFNT 1.01", 9);
	for (int value : {w, h, 0, 255})
		word(out, value);
	for (int cp = 0; cp < 256; ++cp) {
		word(out, w);
		word(out, h);
		const bool blank = cp == 0 || cp == ' ';
		word(out, blank ? NULL_HCHAR : 0);
		word(out, 0); // high half of the 32-bit flags
		if (!blank)
			for (int y = 0; y < h; ++y)
				for (int x = 0; x < w; ++x)
					out.put(char(pixel(x, y)));
	}
	out.close();
	check(out.good(), "Cannot write height font fixture");
}

template<class Pixel>
void write_bitmap_font(const std::filesystem::path &path, int w, int h, Pixel pixel) {
	std::filesystem::create_directories(path.parent_path());
	std::ofstream out(path, std::ios::binary);
	for (int value : {w, h, 256})
		word(out, value);
	for (int cp = 0; cp < 256; ++cp)
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x)
				out.put(cp == ' ' ? 0 : char(pixel(cp, x, y)));
	out.close();
	check(out.good(), "Cannot write bitmap font fixture");
}
} // namespace test
