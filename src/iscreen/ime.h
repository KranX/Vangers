#ifndef VANGERS_ISCREEN_IME_H
#define VANGERS_ISCREEN_IME_H

#include <SDL3/SDL.h>
#include <functional>
#include <string>
#include <string_view>

// One SDL window, one focused editor. The preedit never enters the field's
// storage, character budget, undo history or network/save serialization.
namespace vangers::ime {
void start();
void stop();
bool composing();
// Consumes editing updates and composition keys, not committed text.
bool consume(const SDL_Event &event);

struct Line {
	std::string text;
	int advance = 0;
	int start = 0, width = 0, caret = 0, selection = 0;
	void place(int x, int y, int height) const;
};

using Measure = std::function<int(const char *)>;
// ACS and iscreen store a blinking ASCII cursor as the final byte.
Line field_line(const char *value, int width, const Measure &measure);

// Replace the current selection for display only. All measurements use the
// field's own font, including its spacing and fallback metrics.
Line preview(std::string_view before, std::string_view after, int width, const Measure &measure);
} // namespace vangers::ime
#endif
