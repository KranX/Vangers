#include "ime.h"

#include "../global.h"
#include "../settings/text_encoding.h"
#include "../text/utf8.h"

#include <algorithm>

namespace vangers::ime {
namespace {
std::string preedit;
std::size_t cursor, selected;

void clear_preedit() {
	preedit.clear();
	cursor = selected = 0;
	XGR_Obj.textCursor = {};
}
} // namespace

void start() {
	clear_preedit();
	if (!SDL_StartTextInput(XGR_Obj.get_window()))
		ErrH.Abort(SDL_GetError(), XERR_USER, 0);
}

void stop() {
	clear_preedit();
	SDL_StopTextInput(XGR_Obj.get_window());
}

bool composing() {
	return !preedit.empty();
}

bool consume(const SDL_Event &event) {
	if (event.type == SDL_EVENT_TEXT_INPUT) {
		clear_preedit();
		return false; // Only the editor commits text and applies its normal filters.
	}
	if (event.type != SDL_EVENT_TEXT_EDITING)
		return composing() && event.type == SDL_EVENT_KEY_DOWN;

	preedit = event.edit.text ? event.edit.text : "";
	if (!settings::is_valid_utf8(preedit) ||
		std::any_of(preedit.begin(), preedit.end(), [](unsigned char c) {
			return c < 32 || c == 127;
		}))
		preedit.clear();
	// SDL reports Unicode character indices, not byte offsets. A backend
	// without a cursor supplies -1; anchor its candidates at the end.
	cursor = event.edit.start < 0 ? preedit.size() : text::prefix_bytes(preedit, event.edit.start);
	selected = text::prefix_bytes(
		std::string_view(preedit).substr(cursor), std::max(0, event.edit.length)
	);
	return true;
}

Line field_line(const char *value, int width, const Measure &measure) {
	std::string prefix = value;
	if (!prefix.empty())
		prefix.pop_back();
	if (composing())
		return preview(prefix, {}, width, measure);
	// Reserve the underscore's advance even when it blinks as a space.
	return {value, measure((prefix + '_').c_str()), measure(prefix.c_str())};
}

Line preview(std::string_view before, std::string_view after, int width, const Measure &measure) {
	Line line;
	line.text = before;
	line.text += preedit;
	line.text += after;
	const auto caret = before.size() + cursor;
	std::size_t left = 0, right = line.text.size();
	// Readings can be much longer than the resulting kanji. If necessary
	// scroll around the active clause without splitting a UTF-8 character.
	line.advance = measure(line.text.c_str());
	if (line.advance > width) {
		left = right = caret;
		const auto fill_right = [&](std::size_t end) {
			while (right < end) {
				const auto next =
					right + text::prefix_bytes(std::string_view(line.text).substr(right), 1);
				if (measure(line.text.substr(left, next - left).c_str()) > width)
					break;
				right = next;
			}
		};
		// Prioritize the selected clause, then the preceding context.
		const auto clause =
			selected ? selected : text::prefix_bytes(std::string_view(preedit).substr(cursor), 1);
		fill_right(caret + clause);
		while (left) {
			const char *p = line.text.data() + left;
			SDL_StepBackUTF8(line.text.data(), &p);
			const auto prev = static_cast<std::size_t>(p - line.text.data());
			if (measure(line.text.substr(prev, right - prev).c_str()) > width)
				break;
			left = prev;
		}
		fill_right(line.text.size());
		line.text = line.text.substr(left, right - left);
		line.advance = measure(line.text.c_str());
	}
	const auto x = [&](std::size_t pos) {
		return measure(line.text.substr(0, std::clamp(pos, left, right) - left).c_str());
	};
	line.start = x(before.size());
	line.width = x(before.size() + preedit.size()) - line.start;
	line.caret = x(caret) - line.start;
	line.selection = x(caret + selected) - line.start - line.caret;
	return line;
}

void Line::place(int x, int y, int height) const {
	XGR_Obj.textCursor = {{x + start, y, width, height}, caret, selection};
}
} // namespace vangers::ime
