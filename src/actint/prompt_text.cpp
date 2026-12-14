#include "../global.h"

#include "../3d/3d_math.h"
#include "../3d/3dgraph.h"
#include "../3d/3dobject.h"
#include "../3d/parser.h"
#include "../backg.h"
#include "../runtime.h"
#include "../text/utf8.h"
#include "../units/effect.h"
#include "../units/hobj.h"
#include "item_api.h"
#include "raster_text.h"

extern int FrameCount;

// Return false at the reveal cursor: later rows are still hidden.
bool aWriteHelpLine(
	int x,
	int y,
	int font,
	int color,
	int space,
	const char *line,
	int &remaining
) {
	const std::string_view text(line);
	const int length = static_cast<int>(vangers::text::text_length(text));
	if (length <= remaining) {
		aOutStrUtf8(x, y, font, color, line, space);
		remaining -= length;
		return true;
	}
	const std::string prefix(text.substr(0, vangers::text::prefix_bytes(text, remaining)));
	aOutStrUtf8(x, y, font, color, prefix.c_str(), space);
	EffD.FireBallData[2].Show2(x + aStrLenUtf8(prefix.c_str(), font, space), y, FrameCount);
	EffD.FireBallData[2].CheckOut(FrameCount);
	return false;
}
