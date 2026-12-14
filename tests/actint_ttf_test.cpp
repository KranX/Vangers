#include "actint/ttf_font.h"
#include "text/glyph_surface.h"
#include <SDL3_ttf/SDL_ttf.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
void check(bool condition, const char *message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(1);
	}
}

std::vector<uint8_t> ink(const vangers::actint::TextLayout &layout, int w, int h) {
	std::vector<uint8_t> result(w * h);
	layout.paint(result.data(), w, h, 0, 0);
	return result;
}

void indexed_paint() {
	using namespace vangers::actint;
	TtfFont font;
	FontStyle style;
	style.range = true;
	style.colour = 48 | (80u << 16);
	style.colour_size = 1 | (2u << 16);
	const auto layout = font.layout("Я猫8", style);
	const int w = layout.width, h = layout.height;
	const auto pixels = ink(layout, w, h);
	bool dim = false, bright = false, number = false;
	for (auto p : pixels) {
		check(!p || (p > 48 && p <= 63) || (p > 80 && p <= 87), "Ink left its palette bank");
		dim |= p > 48 && p < 63;
		bright |= p == 63;
		number |= p > 80;
	}
	check(dim && bright && number, "Indexed text lost coverage or highlighted numbers");

	// Verify both clipping stages, including negative origin, shifted rows,
	// background in empty cells, parent clipping and guard bytes.
	const int width = w - 2, height = h - 2;
	std::vector<uint8_t> buffer(width * height + 2, 9);
	const SDL_Rect clip{2, 1, width - 4, height - 3};
	layout.paint(buffer.data() + 1, width, height, -1, -1, &clip);
	check(buffer.front() == 9 && buffer.back() == 9, "Paint escaped destination");
	for (int y = 0; y < height; ++y)
		for (int x = 0; x < width; ++x) {
			const SDL_Point point{x, y};
			const auto p = pixels[(y + 1) * w + x + 1];
			check(
				buffer[1 + y * width + x] == (p && SDL_PointInRect(&point, &clip) ? p : 9),
				"Clipped paint lost ink or overwrote the background"
			);
		}
	const auto before = buffer;
	layout.paint(buffer.data() + 1, width, height, -w, -h);
	layout.paint(buffer.data() + 1, width, height, width, height);
	font.layout("", style).paint(buffer.data() + 1, width, height, 0, 0);
	check(buffer == before, "Offscreen or empty text changed the buffer");
}
} // namespace

int main() {
	indexed_paint();
	vangers::actint::TtfFont font(TEST_FONT);
	vangers::actint::TtfFont embedded;
	vangers::actint::FontStyle style;
	for (const auto family :
		{vangers::actint::FontFamily::Menu, vangers::actint::FontFamily::Display}) {
		const std::string name = family == vangers::actint::FontFamily::Menu ? "Menu" : "Display";
		vangers::actint::TtfFont bundled(family);
		vangers::actint::TtfFont original(
			(std::filesystem::path(TEST_FONT).parent_path() / ("Vangers" + name + "-Regular.ttf"))
				.string(),
			family
		);
		vangers::actint::FontStyle large_style;
		large_style.cell_width = family == vangers::actint::FontFamily::Menu ? 45 : 26;
		large_style.cell_height = 50;
		large_style.spacing = 5;
		large_style.line_spacing = 0;
		large_style.highlight_numbers = false;
		const auto bundled_run = bundled.layout("НОВАЯ ИГРА Ёё09", large_style);
		const auto original_run = original.layout("НОВАЯ ИГРА Ёё09", large_style);
		check(
			bundled_run.width == original_run.width && bundled_run.height == 50,
			"Relief face metrics differ from approved asset"
		);
		const auto rendered = ink(bundled_run, 700, 60);
		check(rendered == ink(original_run, 700, 60), "Menu/Display embedding changed ink");
		check(
			std::any_of(rendered.begin(), rendered.end(), [](auto p) { return p; }),
			"Relief face has no ink"
		);
	}

	// Low-resolution strokes get light vertical grid fitting, but enlarged
	// output retains the unhinted outlines. Exercise both transitions on one face.
	std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> reference_font(
		TTF_OpenFont(TEST_FONT, 18), TTF_CloseFont
	);
	check(bool(reference_font), "Cannot open hinting reference font");
	struct Sample {
		int width, height, scale;
		double weight;
		char32_t cp = U'ь';
	};
	constexpr Sample samples[] = {{10, 18, 1, 0},
		{10, 18, 2, 0},
		{7, 14, 1, 1},
		{7, 14, 2, 0},
		{7, 14, 1, 0, U'8'},
		{7, 14, 2, 0, U'8'},
		{12, 24, 1, 0, U'5'},
		{15, 29, 1, 0, U'0'},
		{10, 16, 1, 0.5},
		{10, 18, 1, 0}};
	for (auto [width, height, scale, weight, cp] : samples) {
		auto cell = style;
		cell.cell_width = width;
		cell.cell_height = height;
		cell.range = width != 10;
		char encoded[5]{};
		SDL_UCS4ToUTF8(cp, encoded);
		const auto run = font.layout(encoded, cell);
		const auto word_width = font.layout("есть", cell).width;
		TTF_SetFontHinting(
			reference_font.get(), height * scale <= 18 ? TTF_HINTING_LIGHT : TTF_HINTING_NONE
		);
		// cfont01 fits halfway between a 12.6px and a 14px em.
		const int xdpi = int(std::lround((width == 7 ? 13.3 : width * 1.8) * 72 * scale));
		const int ydpi = cell.range ? xdpi : height * scale * 72;
		check(
			TTF_SetFontSizeDPI(reference_font.get(), 1, xdpi, ydpi),
			"Cannot size hinting reference font"
		);
		int minx = 0, maxy = 0;
		check(
			TTF_GetGlyphMetrics(reference_font.get(), cp, &minx, nullptr, nullptr, &maxy, nullptr),
			"Cannot measure reference glyph"
		);
		std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> glyph(
			TTF_GetGlyphImage(reference_font.get(), cp, nullptr), SDL_DestroySurface
		);
		check(bool(glyph), "Cannot render reference glyph");
		const auto raster =
			run.image->rasterize(run.ink_bounds.w * scale, run.ink_bounds.h * scale);
		std::vector<uint8_t> expected(raster.pixels.size());
		const int left = scale + minx,
				  top = int(std::lround((1 + height * 15.0 / 18) * scale)) - maxy;
		for (int y = 0; y < glyph->h; ++y) {
			const auto *row = reinterpret_cast<const uint32_t *>(
				static_cast<const uint8_t *>(glyph->pixels) + y * glyph->pitch
			);
			for (int x = 0; x < glyph->w; ++x) {
				const auto alpha = uint8_t(row[x] >> 24);
				if (!alpha)
					continue;
				check(
					left + x >= 0 && left + x < raster.width && top + y >= 0 &&
						top + y < raster.height,
					"Reference ink extends beyond its run allocation"
				);
				expected[(top + y) * raster.width + left + x] =
					vangers::text::glyph::strengthen_ink(alpha, weight);
			}
		}
		for (size_t i = 0; i < expected.size(); ++i)
			check(raster.pixels[i].alpha == expected[i], "Unexpected glyph raster/hinting");
		check(
			font.layout("есть", cell).width == word_width, "Drawing hinting changed layout metrics"
		);
	}
	// Original 7x14 shop advances, including one pixel of caller spacing.
	// Keep a small tolerance for proportional outlines; no private BML required.
	{
		auto shop = style;
		shop.cell_width = 7;
		shop.cell_height = 14;
		shop.range = true;
		shop.space_width = 5;
		shop.colour = 48 | (64u << 16);
		check(font.layout(" \u00a0", shop).width == 12, "Compact spaces lost their bearings");
		check(
			std::abs(font.layout("Броня: 90 Скорость: 8", shop).width - 136) <= 3 &&
				std::abs(font.layout("Armor: 90 Velocity: 8", shop).width - 132) <= 3,
			"Compact shop rows drifted from the bitmap panel"
		);
		const auto price = font.layout("価格： 5477 $", shop);
		shop.highlight_numbers = false;
		const auto plain = font.layout("価格： 5477 \uE000", shop);
		check(price.width == plain.width, "Price highlighting changed compact advances");
		const auto a = price.image->rasterize(price.ink_bounds.w, price.ink_bounds.h);
		const auto b = plain.image->rasterize(plain.ink_bounds.w, plain.ink_bounds.h);
		for (size_t i = 0; i < a.pixels.size(); ++i)
			check(a.pixels[i].alpha == b.pixels[i].alpha, "Price colour changed compact ink");
	}
	const auto disk_layout = font.layout("Привет 09", style);
	const auto embedded_layout = embedded.layout("Привет 09", style);
	check(
		disk_layout.width == embedded_layout.width &&
			disk_layout.height == embedded_layout.height &&
			ink(disk_layout, 200, 30) == ink(embedded_layout, 200, 30),
		"Embedded and source font must have identical metrics and pixels"
	);
	for (const auto text : {"Welcome back, poor pilgarlic!", "Очнулся, жалкий?", "Ёж ёлка 09 $"}) {
		const auto layout = font.layout(text, style);
		check(
			layout.width > 0 && layout.height == 19, "Single-line metrics must use the source cell"
		);
		const auto pixels = ink(layout, layout.width, layout.height);
		check(
			std::any_of(pixels.begin(), pixels.end(), [](auto v) { return v; }),
			"TTF must render real ink"
		);
	}
	check(font.layout("A\nБ", style).height == 38, "Multiline height must match drawing");
	check(font.layout("A\rB", style).width == font.layout("AB", style).width, "CR is not a glyph");
	const auto a = font.layout("A", style).width;
	style.spacing = 3;
	check(
		font.layout("AA", style).width == 2 * a + 4, "Existing TTF tracking must not be added twice"
	);
	style = {};
	style.colour = 7 | (9u << 8) | (11u << 16) | (13u << 24);
	const auto coloured = font.layout("A1$", style).image->rasterize(90, 60);
	const auto has_colour = [&](int colour, bool border = false) {
		return std::any_of(coloured.pixels.begin(), coloured.pixels.end(), [&](auto p) {
			return border ? p.border_alpha && p.border == colour : p.alpha && p.colour == colour;
		});
	};
	check(
		has_colour(7) && has_colour(11) && has_colour(9, true) && has_colour(13, true),
		"Standard-font fill/border and numeric/currency highlight must remain separate"
	);
	style.range = true;
	style.colour = 32 | (64u << 16);
	style.colour_size = 1 | (2u << 16);
	const auto ranged = font.layout("A1", style).image->rasterize(60, 40);
	bool normal = false, highlighted = false;
	for (auto p : ranged.pixels) {
		if (p.alpha) {
			normal |= p.colour == 47;
			highlighted |= p.colour == 71;
		}
		check(!p.border_alpha, "Range fonts must not grow a standard-font border");
	}
	check(
		normal && highlighted, "Range colours must select the matching palette bank and intensity"
	);

	style = {};
	auto icons = std::make_shared<std::vector<vangers::actint::FontIcon>>(32);
	(*icons)[30] = {2, 3, std::vector<uint8_t>(180)};
	(*icons)[30].pixels[5 * 10 + 2] = 1;
	(*icons)[30].pixels[5 * 10 + 3] = 2;
	style.icons = icons;
	style.colour = 7 | (9u << 8);
	const auto icon = font.layout("\x1e", style);
	check(icon.width == 6, "Control icons must retain their bitmap bearings and advance");
	const auto icon_pixels = icon.image->rasterize(icon.ink_bounds.w, icon.ink_bounds.h);
	check(
		icon_pixels.pixels[6 * icon.ink_bounds.w + 1].colour == 7 &&
			icon_pixels.pixels[6 * icon.ink_bounds.w + 2].colour == 9,
		"Control icons must retain their original fill/border pixels"
	);
	font.layout("\x1f", style).image->rasterize(30, 30); // Missing icon storage safely falls back.
	check(
		!font.layout("", style).image && font.layout("", style).width == 0,
		"Empty text must not retain an empty draw command"
	);
	for (const auto cell : {std::pair{5, 9}, std::pair{7, 18}, std::pair{20, 18}}) {
		style.cell_width = cell.first;
		style.cell_height = cell.second;
		const auto layout = font.layout("Ёж 09", style);
		const auto raster =
			layout.image->rasterize(layout.ink_bounds.w * 3 / 2, layout.ink_bounds.h * 3 / 2);
		check(
			std::any_of(raster.pixels.begin(), raster.pixels.end(), [](auto p) { return p.alpha; }),
			"Narrow/wide source cells and fractional scaling must render native ink"
		);
	}
	// U+E000 has no CP866 representation: this also guards against accidentally
	// routing the native backend back through the legacy bitmap codec.
	style = {};
	const auto currency = font.layout("$", style),
			   private_currency = font.layout("\xee\x80\x80", style);
	check(
		currency.width == private_currency.width &&
			ink(currency, 20, 22) == ink(private_currency, 20, 22),
		"Native Unicode currency alias must not become the CP866 fallback glyph"
	);
	// ACS FNC faces use fixed cells, even for narrow letters, spaces and new
	// Unicode scalars. Ordinary actint/iscreen roles remain proportional.
	vangers::actint::TtfFont display(vangers::actint::FontFamily::Display);
	for (const auto cell : {std::pair{20, 39}, std::pair{16, 31}}) {
		vangers::actint::FontStyle fixed;
		fixed.cell_width = cell.first;
		fixed.cell_height = cell.second;
		const auto proportional = display.layout("Свободно", fixed).width;
		fixed.fixed_pitch = true;
		for (const auto text : {"Свободно", "iiiiiiii", "ШШШШШШШШ", " A_Ё日😀$!"})
			check(
				display.layout(text, fixed).width == 8 * (cell.first + 1),
				"ACS pitch must count Unicode scalars, not proportional advances/UTF-8 bytes"
			);
		check(
			display.layout("ПАУЗА", fixed).width == 5 * (cell.first + 1),
			"ACS heading lost its original pitch"
		);
		check(
			display.layout("A\nББ", fixed).width == 2 * (cell.first + 1),
			"Fixed-pitch multiline width changed"
		);
		check(
			proportional != display.layout("Свободно", fixed).width,
			"Fixed-pitch opt-in changed the default layout"
		);
		for (const auto text : {"A", "Ё", "_"}) {
			fixed.fixed_pitch = false;
			const auto a = display.layout(text, fixed);
			fixed.fixed_pitch = true;
			const auto b = display.layout(text, fixed);
			check(
				ink(a, 50, 50) == ink(b, 50, 50),
				"Fixed pitch stretched or repositioned a glyph's outline"
			);
		}
		// The 16/20px fallback must keep even one-pixel gaps in the raised face.
		// Its projected body is separate from the front mask.
		const auto plain = display.layout("記録", fixed);
		fixed.range = fixed.embossed = true;
		const auto raised = display.layout("記録", fixed);
		const auto a = plain.image->rasterize(plain.ink_bounds.w, plain.ink_bounds.h);
		const auto b = raised.image->rasterize(raised.ink_bounds.w, raised.ink_bounds.h);
		const int pad = plain.ink_bounds.x - raised.ink_bounds.x;
		for (int y = 0; y < a.height; ++y)
			for (int x = 0; x < a.width; ++x)
				check(
					bool(a.pixels[y * a.width + x].alpha) ==
						bool(b.pixels[(y + pad) * b.width + x + pad].alpha),
					"ACS fallback filled a gap or lost a stroke"
				);
	}
	// ACS material uses only TTF ink, with small optical compensation and an
	// unchanged advance. Exercise Latin, Cyrillic and non-CP866 ink.
	for (const auto family :
		{vangers::actint::FontFamily::Text, vangers::actint::FontFamily::Display}) {
		vangers::actint::TtfFont surface_font(family);
		vangers::actint::FontStyle material;
		material.fixed_pitch = true;
		material.cell_width = 20;
		material.cell_height = 39;
		material.colour = 48;
		material.colour_size = 1;
		material.range = material.zero_range_transparent = true;
		material.highlight_numbers = false;
		const auto flat = surface_font.layout("AO Ёж $\xee\x80\x80", material);
		material.embossed = true;
		const auto shaded = surface_font.layout("AO Ёж $\xee\x80\x80", material);
		check(
			flat.width == shaded.width && flat.height == shaded.height,
			"Material changed layout metrics"
		);
		for (int scale : {1, 2}) {
			const auto a =
				flat.image->rasterize(flat.ink_bounds.w * scale, flat.ink_bounds.h * scale);
			const auto b =
				shaded.image->rasterize(shaded.ink_bounds.w * scale, shaded.ink_bounds.h * scale);
			const auto repeat = shaded.image->rasterize(b.width, b.height);
			const auto flat_again = flat.image->rasterize(a.width, a.height);
			for (size_t i = 0; i < a.pixels.size(); ++i)
				check(
					a.pixels[i].alpha == flat_again.pixels[i].alpha,
					"ACS optical compensation modified cached glyph ink in another role"
				);
			bool levels[16]{};
			bool shadow = false, sharpened_edge = false;
			for (int y = 0; y < a.height; ++y)
				for (int x = 0; x < a.width; ++x) {
					const auto flat_alpha = a.pixels[size_t(y) * a.width + x].alpha;
					const int dx = (flat.ink_bounds.x - shaded.ink_bounds.x) * scale;
					const int dy = (flat.ink_bounds.y - shaded.ink_bounds.y) * scale;
					const auto surface_alpha = b.pixels[size_t(y + dy) * b.width + x + dx].alpha;
					sharpened_edge |= surface_alpha < flat_alpha;
					check(!flat_alpha || surface_alpha, "Surface contrast erased a thin stroke");
					check(
						flat_alpha < 128 || surface_alpha >= 128,
						"Surface contrast eroded the solid stroke core"
					);
					if (scale == 2)
						check(
							flat_alpha <= surface_alpha,
							"Large native glyphs must keep their original antialiasing"
						);
				}
			check(
				sharpened_edge == (scale == 1), "Edge contrast must target small native glyphs only"
			);
			for (size_t i = 0; i < b.pixels.size(); ++i) {
				const auto &pixel = b.pixels[i], &again = repeat.pixels[i];
				check(
					pixel.colour == again.colour && pixel.alpha == again.alpha &&
						pixel.border == again.border && pixel.border_alpha == again.border_alpha,
					"Surface grain changes between frames"
				);
				if (pixel.alpha) {
					check(
						pixel.colour > 48 && pixel.colour <= 63, "Surface escaped its palette ramp"
					);
					levels[pixel.colour - 48] = true;
				}
				// The raised body must visibly protrude, not disappear inside the
				// antialiased face as the rejected shallow material did.
				shadow |= pixel.border_alpha && !pixel.alpha;
			}
			check(
				std::count(std::begin(levels), std::end(levels), true) >= 6,
				"Surface lost its light/shade/grain variation"
			);
			check(shadow, "Raised body no longer protrudes outside the face");
		}
		for (double scale : {1.25, 1.5}) {
			const auto a = shaded.image->rasterize(
				int(shaded.ink_bounds.w * scale), int(shaded.ink_bounds.h * scale)
			);
			const auto b = shaded.image->rasterize(a.width, a.height);
			check(
				std::any_of(a.pixels.begin(), a.pixels.end(), [](auto p) { return p.alpha; }),
				"Fractional ACS surface has no ink"
			);
			for (size_t i = 0; i < a.pixels.size(); ++i)
				check(
					a.pixels[i].colour == b.pixels[i].colour &&
						a.pixels[i].alpha == b.pixels[i].alpha &&
						a.pixels[i].border_alpha == b.pixels[i].border_alpha,
					"Fractional ACS surface changes between frames"
				);
		}
		// Hover/selection palette changes must not change material or its coverage.
		material.colour += 16;
		const auto selected = surface_font.layout("AO Ёж $\xee\x80\x80", material);
		const auto a = shaded.image->rasterize(shaded.ink_bounds.w, shaded.ink_bounds.h);
		const auto b = selected.image->rasterize(selected.ink_bounds.w, selected.ink_bounds.h);
		for (size_t i = 0; i < a.pixels.size(); ++i) {
			check(
				a.pixels[i].alpha == b.pixels[i].alpha &&
					a.pixels[i].border_alpha == b.pixels[i].border_alpha,
				"Palette state changed material coverage"
			);
			if (a.pixels[i].alpha)
				check(b.pixels[i].colour == a.pixels[i].colour + 16, "Palette state changed grain");
		}
	}

	const std::string unicode = "Привет 日本 😀";
	font.layout(unicode, style);
	check(unicode == "Привет 日本 😀", "Missing-glyph fallback must not alter UTF-8 storage");
	bool rejected = false;
	try {
		font.layout("\xff", style);
	} catch (const std::invalid_argument &) {
		rejected = true;
	}
	check(rejected, "Invalid UTF-8 must not be interpreted as legacy bytes");

	std::cout << "Indexed text and TTF metrics passed\n";
}
