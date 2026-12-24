#ifndef VANGERS_ACTINT_TTF_FONT_H
#define VANGERS_ACTINT_TTF_FONT_H

#include "text/raster.h"

#include <memory>
#include <string>
#include <string_view>

namespace vangers::actint {

enum class FontFamily { Text, Menu, Display };

struct FontIcon {
	int left = 0, right = 0;
	std::vector<uint8_t> pixels;
};

struct FontStyle {
	int cell_width = 10;
	int cell_height = 18;
	int spacing = 1;
	int space_width = 0; // Zero uses the proportional face's advance.
	// ACS uses fixed cells; other roles keep proportional TTF advances.
	bool fixed_pitch = false;
	int line_spacing = 1;
	uint32_t colour = 255;
	uint32_t colour_size = 0;
	bool range = false;
	// Procedural palette bevel/grain from the TTF mask, never legacy letter pixels.
	bool embossed = false;
	// ACS discards range pixels that become zero after the palette shift.
	bool zero_range_transparent = false;
	bool highlight_numbers = true;
	std::shared_ptr<const std::vector<FontIcon>> icons;
};

struct TextLayout {
	int width = 0, height = 0;
	SDL_Rect ink_bounds{};
	std::shared_ptr<const text::Image> image;
	bool uses_fallback = false; // At least one glyph used the secondary face.
	void paint(
		uint8_t *buffer,
		int width,
		int height,
		int x,
		int y,
		const SDL_Rect *clip = nullptr,
		text::Underlay *background = nullptr
	) const;
};

// Historical role face plus a coverage-selected fallback. Old fixed vertical
// placement remains encoded in the primary outlines.
// Layout uses font units; resizing a window must not change wrapping/hit boxes.
class TtfFont {
  public:
	TtfFont();
	explicit TtfFont(FontFamily family);
	explicit TtfFont(const std::string &path, FontFamily family = FontFamily::Text);
	~TtfFont();
	TtfFont(const TtfFont &) = delete;
	TtfFont &operator=(const TtfFont &) = delete;
	TextLayout layout(std::string_view text, const FontStyle &style) const;
	// Checks the same ordered chain as layout, without the final '?' substitute.
	bool has_glyph(char32_t codepoint) const;
	std::vector<char32_t> missing_glyphs(std::string_view text) const;

  private:
	struct Face;
	std::shared_ptr<Face> face_;
};

} // namespace vangers::actint

#endif
