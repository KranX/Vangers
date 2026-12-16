#include "iscreen/relief_font.h"
#include "text/grain.h"
#include "text/inside_distance.h"

#include <cstdlib>
#include <iostream>
#include <new>

// Exercise both caches without private game assets; ACS uses the embedded font.
HFont **HFntTable = nullptr;
int iNumFonts = 0;

namespace {
bool count_allocations = false;
size_t allocations = 0;

struct Outline: vangers::text::Image {
	mutable int calls = 0;
	vangers::text::Raster rasterize(int width, int height) const override {
		++calls;
		return {width, height, std::vector<vangers::text::Pixel>(size_t(width) * height, {0, 255})};
	}
};

struct MenuStrokes: vangers::text::Image {
	vangers::text::Raster rasterize(int width, int height) const override {
		vangers::text::Raster mask{
			width, height, std::vector<vangers::text::Pixel>(size_t(width) * height)};
		// A wide stem, two hairlines and faint coverage in the gap.
		constexpr uint8_t alpha[15] = {
			255, 255, 255, 255, 255, 255, 255, 48, 0, 255, 48, 255, 0, 0, 0};
		for (int y = 2 * height / 14; y < 12 * height / 14; ++y)
			for (int x = 0; x < width; ++x)
				mask.pixels[size_t(y) * width + x].alpha = alpha[x * 15 / width];
		return mask;
	}
};

bool menu_strokes_keep_relief() {
	vangers::iscreen::ReliefGlyph glyph;
	glyph.outline = std::make_shared<MenuStrokes>();
	glyph.decorative = true;
	const auto &heights = glyph.heights(15, 14);
	const auto level = [&](int x, int y) { return heights[y * 15 + x] - HFONT_NULL_LEVEL; };
	// A nonzero shoulder paints a whole terrain cell. Preserve contrast
	// inside fine strokes without expanding them into adjacent cells.
	for (int y = 3; y < 11; ++y) {
		if (level(7, y) || level(8, y) || level(10, y) || level(12, y))
			return false;
		if (level(9, y) < 8 || level(11, y) < 8)
			return false;
		if (level(3, y) <= level(9, y) || level(3, y) > 29)
			return false;
	}
	return level(3, 0) == 0;
}
} // namespace

void *operator new(std::size_t size) {
	if (count_allocations)
		++allocations;
	if (auto *p = std::malloc(size ? size : 1))
		return p;
	throw std::bad_alloc();
}
void operator delete(void *p) noexcept {
	std::free(p);
}
void operator delete(void *p, std::size_t) noexcept {
	std::free(p);
}

int main() {
	if (!menu_strokes_keep_relief()) {
		std::cerr << "Thin menu strokes lost contrast or filled their counter\n";
		return 1;
	}
	const auto solid = vangers::text::inside_distance(5, 5, [](int, int) { return 255; });
	if (solid != std::vector<float>{
					 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 2, 3, 2, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1})
		return 1;
	const auto hole = vangers::text::inside_distance(5, 5, [](int x, int y) {
		return x == 2 && y == 2 ? 127 : 128;
	});
	if (hole[12] != 0 || hole[11] != 1 || hole[6] != 1.41421356f)
		return 1;
	for (int x = -3; x < 4; ++x) {
		const double a = vangers::text::grain(x, 5), b = vangers::text::grain(x + 1, 5);
		if (vangers::text::smooth_grain(x, 5) != a ||
			std::abs(vangers::text::smooth_grain(x + 0.5, 5) - (a + b) / 2) > 1e-12)
			return 1;
	}

	vangers::iscreen::ReliefGlyph glyph;
	auto outline = std::make_shared<Outline>();
	glyph.outline = outline;
	count_allocations = true;
	const auto &first = glyph.heights(32, 50);
	count_allocations = false;
	if (!allocations || first.empty() || outline->calls != 1)
		return 1;
	const auto *pixels = first.data();
	allocations = 0;
	bool same = true;
	count_allocations = true;
	for (int i = 0; i < 1000; ++i) {
		const auto &hit = glyph.heights(32, 50);
		same &= &hit == &first && hit.data() == pixels;
	}
	count_allocations = false;
	if (allocations || !same || outline->calls != 1) {
		std::cerr << "Height cache hit allocated/copied/rasterized: " << allocations << '\n';
		return 1;
	}
	// ACS retains only the last native-size raster for an immutable run. A
	// cache hit allocates the returned pixel copy, not masks/height fields.
	vangers::actint::TtfFont font(vangers::actint::FontFamily::Display);
	vangers::actint::FontStyle style;
	style.cell_width = 20;
	style.cell_height = 39;
	style.range = style.embossed = style.fixed_pitch = true;
	const auto run = font.layout("Свободно", style);
	for (int scale : {1, 2, 1}) {
		const auto first = run.image->rasterize(run.ink_bounds.w * scale, run.ink_bounds.h * scale);
		allocations = 0;
		count_allocations = true;
		const auto second = run.image->rasterize(first.width, first.height);
		count_allocations = false;
		if (allocations != 1 || first.pixels.size() != second.pixels.size()) {
			std::cerr << "ACS surface cache regenerated glyphs: " << allocations << '\n';
			return 1;
		}
		for (size_t i = 0; i < first.pixels.size(); ++i) {
			const auto &a = first.pixels[i], &b = second.pixels[i];
			if (a.colour != b.colour || a.alpha != b.alpha || a.border != b.border ||
				a.border_alpha != b.border_alpha)
				return 1;
		}
		// Zero-allocation shared cache hit via rasterize_cached().
		allocations = 0;
		count_allocations = true;
		const auto cached_a = run.image->rasterize_cached(first.width, first.height);
		const auto cached_b = run.image->rasterize_cached(first.width, first.height);
		count_allocations = false;
		if (allocations != 0 || !cached_a || cached_a.get() != cached_b.get()) {
			std::cerr << "ACS rasterize_cached allocated on warm hit: " << allocations << '\n';
			return 1;
		}
	}
	// Non-embossed TTF runs also retain their last native-size raster with zero
	// allocations on warm hits for repeated raster requests.
	vangers::actint::TtfFont text_font;
	vangers::actint::FontStyle flat_style;
	const auto flat_run = text_font.layout("Подиш / Podish / ポディシュ", flat_style);
	const auto flat_first =
		flat_run.image->rasterize_cached(flat_run.ink_bounds.w * 2, flat_run.ink_bounds.h * 2);
	allocations = 0;
	count_allocations = true;
	const auto flat_second =
		flat_run.image->rasterize_cached(flat_first->width, flat_first->height);
	count_allocations = false;
	if (allocations != 0 || !flat_second || flat_first.get() != flat_second.get()) {
		std::cerr << "Flat TTF rasterize_cached allocated on warm hit: " << allocations << '\n';
		return 1;
	}
	flat_run.image->release_cache();
	if (flat_first.use_count() != 2) {
		std::cerr << "release_cache did not drop internal raster reference\n";
		return 1;
	}
	return 0;
}
