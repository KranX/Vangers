#ifndef VANGERS_TEXT_LAYER_H
#define VANGERS_TEXT_LAYER_H

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace xgr::text {

// Coverage is independent of palette colour: fades must not require glyph reloads.
struct Pixel {
	uint8_t colour = 0;
	uint8_t alpha = 0;
	uint8_t border = 0;
	uint8_t border_alpha = 0;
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
};

// One per SDL text texture. Keep the last upload for exact pixel comparisons.
struct TextureCache {
	int width = 0, height = 0;
	int source_width = 0, source_height = 0;
	uint64_t version = 0;
	SDL_Rect bounds{};
	std::array<SDL_Color, 256> palette{};
	std::vector<uint8_t> occlusion;
	std::vector<uint32_t> pixels;
	std::vector<uint32_t> scratch;
	const uint32_t *at(int x, int y) const {
		return pixels.data() + size_t(y) * width + x;
	}
};

// A native-resolution companion to a logical, indexed surface. Bitmap writes
// erase coverage; copies carry coverage with them. It is not a second UI tree.
// Masks use logical pixels only for occlusion, never for the glyph contours.
class Layer {
  public:
	Layer(int width = 0, int height = 0);
	void clear();
	bool empty() const;
	void paint(SDL_Rect bounds, std::shared_ptr<const Image> image, const SDL_Rect *clip = nullptr);
	// Remove this caller-owned image without erasing neighbouring text.
	void remove(const Image *image);
	void erase(SDL_Rect bounds, const uint8_t *mask = nullptr, int pitch = 0);
	void copy(
		const Layer &source,
		SDL_Rect from,
		int x,
		int y,
		const uint8_t *mask = nullptr,
		int pitch = 0
	);
	// Premultiplied ARGB8888 output; the caller supplies the current palette.
	std::vector<uint32_t> render(
		int width,
		int height,
		const SDL_Color *palette,
		const uint8_t *occlusion = nullptr,
		int pitch = 0
	) const;
	// A region limits the packed output, not the rasterization scale or origin.
	void render_into(
		std::vector<uint32_t> &output,
		int width,
		int height,
		int source_width,
		int source_height,
		const SDL_Color *palette,
		const uint8_t *occlusion = nullptr,
		int pitch = 0,
		const SDL_Rect *region = nullptr
	) const;
	// Returns the native rectangle to upload, or an empty rectangle.
	// Indexed and RGBA overlays share a logical pitch in pixels.
	SDL_Rect update(
		TextureCache &cache,
		int width,
		int height,
		int source_width,
		int source_height,
		const SDL_Color *palette,
		const uint8_t *indexed = nullptr,
		const uint32_t *rgba = nullptr,
		int pitch = 0
	) const;
	uint64_t version() const {
		return version_;
	}
	int width() const {
		return width_;
	}
	int height() const {
		return height_;
	}

  private:
	struct Draw {
		SDL_Rect bounds;
		std::shared_ptr<const Image> image;
		std::vector<uint8_t> visible;
	};
	int width_, height_;
	uint64_t version_ = 0;
	std::vector<Draw> draws_;
	void prune();
	SDL_Rect update_occlusion(
		TextureCache &cache,
		const uint8_t *indexed,
		const uint32_t *rgba,
		int pitch
	) const;
};

// Only explicitly registered surfaces participate. The bitmap path keeps this
// disabled, and unrelated render buffers never acquire text state implicitly.
extern bool enabled;
// Fast inline guard for per-pixel callers (3D particles/effects): non-null only
// for a buffer verified to have no text draws, cleared whenever a caller obtains
// a Layer* for that buffer.
extern const void *hot_empty_buffer;
Layer *find(const void *buffer);
Layer *prepare(const void *buffer, int width, int height, bool clear = true);
void forget(const void *buffer);
void erase(const void *buffer, SDL_Rect bounds, const uint8_t *mask = nullptr, int pitch = 0);
void erase_pixel(const void *buffer, int x, int y);
void clear(const void *buffer);

} // namespace xgr::text

#endif
