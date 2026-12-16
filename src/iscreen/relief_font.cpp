#include "relief_font.h"

#include "settings/settings.h"
#include "settings/text_encoding.h"
#include "text/grain.h"
#include "text/inside_distance.h"
#include "text/utf8.h"

extern HFont **HFntTable;
extern int iNumFonts;

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace vangers::iscreen {
namespace {
std::vector<std::unique_ptr<ReliefFont>> faces;
}
ReliefFont *relief_font(int index) {
	if (!settings::settings_manager().get().video.ttf_text || !HFntTable || index < 0 ||
		index >= iNumFonts)
		return nullptr;
	if (faces.empty())
		faces.resize(iNumFonts);
	if (!faces[index])
		faces[index] = std::make_unique<ReliefFont>(
			*HFntTable[index],
			index == menu_font_index ? actint::FontFamily::Menu : actint::FontFamily::Display,
			index == 2
		);
	return faces[index].get();
}
void free_relief_fonts() {
	faces.clear();
}

namespace {
constexpr int ss = 4; // Samples per logical pixel on each axis.

// Sample the distance field at logical pixel centres within one bevel
// (two pixels). Its local maximum estimates the half-width of the stroke.
double stroke_radius(const std::vector<float> &d, int width, int height, int x, int y) {
	float radius = 0;
	for (int yy = std::max(0, y - 2); yy <= std::min(height - 1, y + 2); ++yy) {
		const auto row = size_t(yy * ss + ss / 2) * width * ss;
		for (int xx = std::max(0, x - 2); xx <= std::min(width - 1, x + 2); ++xx)
			radius = std::max(radius, d[row + xx * ss + ss / 2]);
	}
	return std::max(0.5f, radius / ss);
}

// Sparse fallback strokes need more weight than tightly packed ones. Taper
// from 1.25 to 0.25 logical pixels per side as ink fills 15–30% of the cell.
int menu_fallback_radius(const text::Raster &mask) {
	double ink = 0;
	for (const auto &pixel : mask.pixels)
		ink += pixel.alpha;
	const double coverage = ink / (255.0 * mask.pixels.size());
	return 1 + int(std::lround(ss * std::clamp((0.30 - coverage) / 0.15, 0.0, 1.0)));
}

// Optical weight, not a new outline or advance. A separable max filter
// widens the mask within the same padded cell; keep the original raster for
// the first pass so traversal order cannot stretch strokes on one side.
void strengthen_strokes(text::Raster &mask, int radius) {
	const int w = mask.width, h = mask.height;
	std::vector<uint8_t> horizontal(size_t(w) * h);
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x) {
			const auto row = size_t(y) * w;
			uint8_t alpha = 0;
			for (int xx = std::max(0, x - radius); xx <= std::min(w - 1, x + radius); ++xx)
				alpha = std::max(alpha, mask.pixels[row + xx].alpha);
			horizontal[row + x] = alpha;
		}
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x) {
			uint8_t alpha = 0;
			for (int yy = std::max(0, y - radius); yy <= std::min(h - 1, y + radius); ++yy)
				alpha = std::max(alpha, horizontal[size_t(yy) * w + x]);
			mask.pixels[size_t(y) * w + x].alpha = alpha;
		}
}
} // namespace

const std::vector<uint8_t> &ReliefGlyph::heights(int width, int height) const {
	if (width <= 0 || height <= 0) {
		static const std::vector<uint8_t> empty;
		return empty;
	}
	const auto key = std::make_pair(width, height);
	if (auto found = height_cache_.find(key); found != height_cache_.end())
		return found->second;
	return height_cache_.emplace(key, generate_heights(width, height)).first->second;
}

std::vector<uint8_t> ReliefGlyph::generate_heights(int width, int height) const {
	std::vector<uint8_t> result(size_t(width) * height, HFONT_NULL_LEVEL);
	if (bitmap) {
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
				result[size_t(y) * width + x] = source
					[size_t(y * source_height / height) * source_width + x * source_width / width];
		return result;
	}
	if (!outline)
		return result;
	const int w = width * ss, h = height * ss;
	auto mask = outline->rasterize(w, h);
	// ReliefGlyph caches the 1-byte height field itself; drop the 4x4 mask.
	outline->release_cache();
	if (!decorative)
		strengthen_strokes(mask, 1);
	else if (fallback)
		strengthen_strokes(mask, menu_fallback_radius(mask));
	const auto d = text::inside_distance(w, h, [&](int x, int y) {
		return mask.pixels[size_t(y) * w + x].alpha;
	});

	const double bevel = (decorative ? 2.0 : 1.2) * height / 52.0;
	for (int y = 0; y < height; ++y)
		for (int x = 0; x < width; ++x) {
			double sum = 0, coverage = 0;
			const double radius = decorative ? stroke_radius(d, width, height, x, y) : bevel;
			const double flank = std::min(bevel, radius);
			// Thin strokes need less depth and grain: a full-strength recess
			// shadows the whole stroke. Fade to the carved face over 4–6 px.
			const double weight = std::clamp(radius - 2.0, 0.0, 1.0);
			const double floor = decorative ? 6 * (1 + weight * text::grain(x, y)) : 12.0;
			const double peak = decorative ? 13 + 11 * weight : 27.0;
			const double texture = decorative ? 0.2 + 0.6 * weight : 1.0;
			for (int sy = 0; sy < ss; ++sy)
				for (int sx = 0; sx < ss; ++sx) {
					const int i = (y * ss + sy) * w + x * ss + sx;
					const double alpha = mask.pixels[i].alpha / 255.0;
					if (!alpha)
						continue;
					coverage += alpha;
					const double distance = std::max(0.0, (d[i] - 0.5) / ss);
					const double px = x + (sx + 0.5) / ss, py = y + (sy + 0.5) / ss;
					double relief =
						floor +
						(peak - floor) * std::sin(std::min(1.0, distance / flank) * 1.5707963268);
					relief *= 0.88 + 0.17 * texture * text::smooth_grain(px / 5.0, py / 5.0) +
							  0.06 * texture * text::smooth_grain(px / 2.3 + 17, py / 2.3 + 29);
					sum += relief * alpha;
				}
			// put_tbuf writes a whole terrain cell even for a faint fringe.
			// Use coverage for the Menu silhouette, not to flatten its edges.
			if (decorative && coverage < (0.25 + 0.25 * weight) * ss * ss)
				continue;
			double relief = sum / (decorative ? coverage : ss * ss);
			// Grain belongs to the FINAL height grid, not the supersampled mask:
			// downsampling must not average the surface texture away.
			relief += (decorative ? 1.75 * texture : 0.945) * text::grain(x + 41, y + 67) *
					  std::min(1.0, relief / 8.0);
			result[size_t(y) * width + x] = uint8_t(
				HFONT_NULL_LEVEL + std::clamp(int(std::lround(relief)), decorative ? 4 : 0, 127)
			);
		}
	return result;
}

ReliefFont::ReliefFont(const HFont &source, actint::FontFamily family, bool icons_only)
	: source_(source), font_(family), icons_only_(icons_only), family_(family) {}

const ReliefGlyph &ReliefFont::glyph(char32_t cp) {
	const auto found = glyphs_.find(cp);
	if (found != glyphs_.end())
		return found->second;
	ReliefGlyph result;
	result.decorative = family_ == actint::FontFamily::Menu;
	const auto legacy = settings::unicode_to_cp866(cp);
	// The legacy lookup preserves existing UI metrics, not height profiles. A new Unicode glyph
	// must never inherit '?' widths or heights merely because CP866 lacks it.
	const bool legacy_character = settings::cp866_to_unicode(legacy) == cp &&
								  legacy >= source_.StartChar && legacy <= source_.EndChar;
	const auto index =
		legacy >= source_.StartChar && legacy <= source_.EndChar ? legacy - source_.StartChar : 0;
	const auto &original = *source_.data[index];
	result.advance = original.SizeX - original.LeftOffs - original.RightOffs;
	result.bitmap = icons_only_ || cp < 32;
	if (result.bitmap) {
		result.source_width = original.SizeX;
		result.source_height = original.SizeY;
		result.source.assign(
			original.HeightMap, original.HeightMap + original.SizeX * original.SizeY
		);
		result.bounds = {-original.LeftOffs, 0, original.SizeX, original.SizeY};
	} else {
		char encoded[5]{};
		*SDL_UCS4ToUTF8(cp, encoded) = 0;
		actint::FontStyle style;
		style.cell_width = source_.SizeX;
		style.cell_height = source_.SizeY;
		style.spacing = style.line_spacing = 0;
		style.highlight_numbers = false;
		const auto layout = font_.layout(encoded, style);
		result.fallback = layout.uses_fallback;
		result.bounds = layout.ink_bounds;
		result.outline = layout.image;
		// Known glyphs keep legacy hit boxes/spacing; newly supplied outlines
		// (e.g. Menu lowercase) use their own advance instead of a blank cell.
		if (!legacy_character || ((original.Flags & NULL_HCHAR) && cp != ' ' && cp != 0xa0))
			result.advance = layout.width;
	}
	return glyphs_.emplace(cp, std::move(result)).first->second;
}

int ReliefFont::width(std::string_view utf8, int spacing) {
	if (!settings::is_valid_utf8(utf8) || utf8.find('\0') != std::string_view::npos)
		throw std::invalid_argument("iscreen relief expects NUL-free UTF-8");
	const auto composed = text::compose_pairs(utf8);
	utf8 = composed;
	int line = 0, maximum = 0;
	const char *cursor = utf8.data();
	size_t left = utf8.size();
	while (left) {
		const auto cp = SDL_StepUTF8(&cursor, &left);
		if (cp == '\r')
			continue;
		if (cp == '\n') {
			maximum = std::max(maximum, line);
			line = 0;
		} else {
			line += glyph(cp).advance + spacing;
		}
	}
	return std::max(maximum, line);
}

} // namespace vangers::iscreen
