#ifndef VANGERS_ACTINT_RASTER_TEXT_H
#define VANGERS_ACTINT_RASTER_TEXT_H

#include <memory>

namespace xgr::text {
class Image;
}
namespace vangers::actint {
struct TextLayout;
}
struct sqFont;

// UTF-8 entry points for actint, dispatched to bitmap or TTF by video.ttf_text.
// The original bitmap APIs remain CP866 for legacy callers and glyph indices.
// Startup has a system font but no actint bitmap tables yet. Returns the advance.
int aOutSystemTextUtf8(int x, int y, sqFont &font, const char *text, int color);
std::shared_ptr<const xgr::text::Image>
aPaintScreenText(int x, int y, const vangers::actint::TextLayout &layout);
void aOutText32(int x, int y, int color, void *text, int font, int hspace, int vspace);
int aTextWidth32(void *text, int font, int hspace);
int aTextHeight32(void *text, int font, int vspace);
int aStrLenUtf8(const void *text, int font, int space);
int aStrLen32Utf8(const void *text, int font, int space);
void aPutStrUtf8(
	int x,
	int y,
	int font,
	int color,
	const void *text,
	int bsx,
	unsigned char *buf,
	int space
);
void aPutStr32Utf8(
	int x,
	int y,
	int font,
	int color,
	int color_size,
	const void *text,
	int bsx,
	void *buf,
	int space
);
// Returned handle identifies the native draw; empty in bitmap mode.
std::shared_ptr<const xgr::text::Image>
aOutStrUtf8(int x, int y, int font, int color, const void *text, int space);
void aOutText32Utf8(int x, int y, int color, const void *text, int font, int hspace, int vspace);
void aOutText32ClipUtf8(
	int x,
	int y,
	int color,
	const void *text,
	int font,
	int hspace,
	int vspace
);
int aTextWidth32Utf8(const void *text, int font, int hspace);
int aTextHeight32Utf8(const void *text, int font, int vspace);

#endif
