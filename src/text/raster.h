#ifndef VANGERS_TEXT_RASTER_H
#define VANGERS_TEXT_RASTER_H

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace vangers::text {

// Coverage is independent of palette colour: fades must not require glyph reloads.
struct Pixel {
	uint8_t colour = 0;
	uint8_t alpha = 0;
	uint8_t border = 0;
	uint8_t border_alpha = 0;
	uint8_t ramp = 0; // Distance from the first colour in this glyph's palette bank.
};

struct Raster {
	int width = 0, height = 0;
	std::vector<Pixel> pixels;
};

class Image {
  public:
	virtual ~Image() = default;
	virtual Raster rasterize(int width, int height) const = 0;
	virtual std::shared_ptr<const Raster> rasterize_cached(int width, int height) const {
		return std::make_shared<Raster>(rasterize(width, height));
	}
	virtual void release_cache() const {}
};

// ACS labels can overhang their background sprites. Remember only the ink
// they wrote, so a shorter replacement does not erase neighbouring labels.
struct Underlay {
	struct Change {
		std::size_t offset;
		uint8_t before, after;
	};
	std::vector<Change> changes;
	const uint8_t *target = nullptr;
	int width = 0, height = 0;

	void restore(uint8_t *buffer, int w, int h) {
		if (target == buffer && width == w && height == h)
			for (auto c : changes)
				if (buffer[c.offset] == c.after)
					buffer[c.offset] = c.before;
		changes.clear();
	}
};

} // namespace vangers::text

#endif
