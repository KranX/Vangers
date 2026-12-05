#include "text_layer.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace xgr::text {
bool enabled = false;
const void *hot_empty_buffer = nullptr;
namespace {
std::unordered_map<const void *, Layer> layers;
uint64_t next_version() {
	static uint64_t counter = 1;
	return counter++;
}
SDL_Rect intersection(SDL_Rect a, SDL_Rect b) {
	SDL_Rect result{};
	SDL_GetRectIntersection(&a, &b, &result);
	return result;
}

uint32_t over(uint32_t dst, Pixel src, const SDL_Color *palette) {
	const auto colour = palette[src.colour];
	const unsigned a = src.alpha, inverse = 255 - a;
	const unsigned r = (colour.r * a + ((dst >> 16) & 255) * inverse + 127) / 255;
	const unsigned g = (colour.g * a + ((dst >> 8) & 255) * inverse + 127) / 255;
	const unsigned b = (colour.b * a + (dst & 255) * inverse + 127) / 255;
	const unsigned alpha = a + ((dst >> 24) * inverse + 127) / 255;
	return (alpha << 24) | (r << 16) | (g << 8) | b;
}
} // namespace

Layer *find(const void *buffer) {
	if (!enabled || !buffer)
		return nullptr;
	const auto found = layers.find(buffer);
	if (found == layers.end())
		return nullptr;
	if (hot_empty_buffer == buffer)
		hot_empty_buffer = nullptr;
	return &found->second;
}

Layer *prepare(const void *buffer, int width, int height, bool reset) {
	if (!enabled || !buffer)
		return nullptr;
	if (hot_empty_buffer == buffer)
		hot_empty_buffer = nullptr;
	auto [it, inserted] = layers.try_emplace(buffer, width, height);
	if (!inserted && (it->second.width() != width || it->second.height() != height))
		it->second = Layer(width, height);
	else if (reset)
		it->second.clear();
	return &it->second;
}

void forget(const void *buffer) {
	if (hot_empty_buffer == buffer)
		hot_empty_buffer = nullptr;
	layers.erase(buffer);
}

void erase(const void *buffer, SDL_Rect bounds, const uint8_t *mask, int pitch) {
	if (!enabled || !buffer || hot_empty_buffer == buffer)
		return;
	const auto found = layers.find(buffer);
	if (found == layers.end() || found->second.empty()) {
		hot_empty_buffer = buffer;
		return;
	}
	found->second.erase(bounds, mask, pitch);
	if (found->second.empty())
		hot_empty_buffer = buffer;
}

void erase_pixel(const void *buffer, int x, int y) {
	if (!enabled || !buffer || hot_empty_buffer == buffer)
		return;
	const auto found = layers.find(buffer);
	if (found == layers.end() || found->second.empty()) {
		hot_empty_buffer = buffer;
		return;
	}
	found->second.erase({x, y, 1, 1});
	if (found->second.empty())
		hot_empty_buffer = buffer;
}

void clear(const void *buffer) {
	if (!enabled || !buffer)
		return;
	const auto found = layers.find(buffer);
	if (found != layers.end())
		found->second.clear();
	hot_empty_buffer = buffer;
}

Layer::Layer(int width, int height): width_(width), height_(height), version_(next_version()) {
	if (width < 0 || height < 0)
		throw std::invalid_argument("Negative text layer dimensions");
}

void Layer::clear() {
	if (draws_.empty())
		return;
	draws_.clear();
	version_ = next_version();
}
bool Layer::empty() const {
	return draws_.empty();
}

void Layer::prune() {
	draws_.erase(
		std::remove_if(
			draws_.begin(),
			draws_.end(),
			[](const Draw &draw) {
				return std::none_of(draw.visible.begin(), draw.visible.end(), [](uint8_t v) {
					return v;
				});
			}
		),
		draws_.end()
	);
}

void Layer::paint(SDL_Rect bounds, std::shared_ptr<const Image> image, const SDL_Rect *limit) {
	if (!image || bounds.w <= 0 || bounds.h <= 0)
		return;
	auto clip = intersection(bounds, {0, 0, width_, height_});
	if (limit)
		clip = intersection(clip, *limit);
	if (clip.w <= 0 || clip.h <= 0)
		return;
	Draw draw{bounds, std::move(image), std::vector<uint8_t>(size_t(bounds.w) * bounds.h)};
	for (int y = clip.y; y < clip.y + clip.h; ++y)
		std::fill_n(
			draw.visible.begin() + size_t(y - bounds.y) * bounds.w + clip.x - bounds.x, clip.w, 255
		);
	draws_.push_back(std::move(draw));
	version_ = next_version();
}

void Layer::remove(const Image *image) {
	const auto before = draws_.size();
	draws_.erase(
		std::remove_if(
			draws_.begin(),
			draws_.end(),
			[image](const Draw &draw) { return draw.image.get() == image; }
		),
		draws_.end()
	);
	if (draws_.size() != before)
		version_ = next_version();
}

void Layer::erase(SDL_Rect bounds, const uint8_t *mask, int pitch) {
	if (bounds.w <= 0 || bounds.h <= 0 || draws_.empty())
		return;
	bool modified = false;
	for (auto &draw : draws_) {
		const auto clip = intersection(bounds, draw.bounds);
		if (clip.w <= 0 || clip.h <= 0)
			continue;
		for (int y = clip.y; y < clip.y + clip.h; ++y) {
			auto *row = draw.visible.data() + size_t(y - draw.bounds.y) * draw.bounds.w;
			const uint8_t *mask_row = mask ? mask + size_t(y - bounds.y) * pitch : nullptr;
			for (int x = clip.x; x < clip.x + clip.w; ++x) {
				if (!mask_row || mask_row[x - bounds.x]) {
					auto &cell = row[x - draw.bounds.x];
					if (cell) {
						cell = 0;
						modified = true;
					}
				}
			}
		}
	}
	if (modified) {
		prune();
		version_ = next_version();
	}
}

void Layer::copy(const Layer &source, SDL_Rect from, int x, int y, const uint8_t *mask, int pitch) {
	if (source.draws_.empty())
		return;
	// Snapshot first: scrolling within one layer must behave like memmove.
	std::vector<Draw> copies;
	const SDL_Rect dest_bounds{0, 0, width_, height_};
	for (const auto &src : source.draws_) {
		const auto clip = intersection(from, src.bounds);
		if (clip.w <= 0 || clip.h <= 0)
			continue;
		Draw dst = src;
		dst.bounds.x += x - from.x;
		dst.bounds.y += y - from.y;
		std::fill(dst.visible.begin(), dst.visible.end(), 0);
		bool any_visible = false;
		for (int sy = clip.y; sy < clip.y + clip.h; ++sy) {
			for (int sx = clip.x; sx < clip.x + clip.w; ++sx) {
				const int dx = sx + x - from.x, dy = sy + y - from.y;
				if (dx < 0 || dy < 0 || dx >= dest_bounds.w || dy >= dest_bounds.h)
					continue;
				if (mask && !mask[size_t(sy - from.y) * pitch + sx - from.x])
					continue;
				const auto offset = size_t(sy - src.bounds.y) * src.bounds.w + sx - src.bounds.x;
				const auto v = src.visible[offset];
				dst.visible[offset] = v;
				if (v)
					any_visible = true;
			}
		}
		if (any_visible)
			copies.push_back(std::move(dst));
	}
	if (!copies.empty()) {
		draws_.insert(draws_.end(), copies.begin(), copies.end());
		version_ = next_version();
	}
}

void Layer::render_into(
	std::vector<uint32_t> &output,
	int width,
	int height,
	int source_width,
	int source_height,
	const SDL_Color *palette,
	const uint8_t *occlusion,
	int pitch
) const {
	if (width <= 0 || height <= 0 || source_width <= 0 || source_height <= 0 || !palette) {
		output.clear();
		return;
	}
	output.assign(size_t(width) * height, 0);
	const double scale_x = double(width) / source_width, scale_y = double(height) / source_height;
	for (const auto &draw : draws_) {
		if (draw.bounds.x + draw.bounds.w <= 0 || draw.bounds.y + draw.bounds.h <= 0 ||
			draw.bounds.x >= source_width || draw.bounds.y >= source_height)
			continue;
		const int left = int(std::lround(draw.bounds.x * scale_x));
		const int top = int(std::lround(draw.bounds.y * scale_y));
		const int right = int(std::lround((draw.bounds.x + draw.bounds.w) * scale_x));
		const int bottom = int(std::lround((draw.bounds.y + draw.bounds.h) * scale_y));
		if (right <= left || bottom <= top)
			continue;
		const auto raster_ptr = draw.image->rasterize_cached(right - left, bottom - top);
		if (!raster_ptr || raster_ptr->width != right - left ||
			raster_ptr->height != bottom - top ||
			raster_ptr->pixels.size() != size_t(raster_ptr->width) * raster_ptr->height)
			throw std::runtime_error("Invalid native text raster dimensions");
		const auto &raster = *raster_ptr;
		for (int y = std::max(0, top); y < std::min(height, bottom); ++y) {
			const int local_y =
				std::min(draw.bounds.h - 1, int((y - top + 0.5) * draw.bounds.h / raster.height));
			const int logical_y = local_y + draw.bounds.y;
			if (logical_y < 0 || logical_y >= source_height)
				continue;
			const auto *vis_row = draw.visible.data() + size_t(local_y) * draw.bounds.w;
			const auto *occ_row = occlusion ? occlusion + size_t(logical_y) * pitch : nullptr;
			const auto *src_row = raster.pixels.data() + size_t(y - top) * raster.width;
			auto *dst_row = output.data() + size_t(y) * width;
			for (int x = std::max(0, left); x < std::min(width, right); ++x) {
				const int local_x = std::min(
					draw.bounds.w - 1, int((x - left + 0.5) * draw.bounds.w / raster.width)
				);
				if (!vis_row[local_x])
					continue;
				const int logical_x = local_x + draw.bounds.x;
				if (logical_x < 0 || logical_x >= source_width)
					continue;
				if (occ_row && occ_row[logical_x])
					continue;
				const auto pixel = src_row[x - left];
				if (pixel.border_alpha)
					dst_row[x] = over(dst_row[x], {pixel.border, pixel.border_alpha}, palette);
				if (pixel.alpha)
					dst_row[x] = over(dst_row[x], pixel, palette);
			}
		}
	}
}

std::vector<uint32_t> Layer::render(
	int width,
	int height,
	const SDL_Color *palette,
	const uint8_t *occlusion,
	int pitch
) const {
	std::vector<uint32_t> output;
	render_into(output, width, height, width_, height_, palette, occlusion, pitch);
	return output;
}

} // namespace xgr::text
