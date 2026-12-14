#ifndef VANGERS_TEXT_UTF8_H
#define VANGERS_TEXT_UTF8_H

#include <string>
#include <string_view>

namespace vangers::text {

// Append one valid Unicode scalar (including U+0000).
inline void append_utf8(std::string &output, char32_t codepoint) {
	if (codepoint <= 0x7f) {
		output.push_back(static_cast<char>(codepoint));
	} else if (codepoint <= 0x7ff) {
		output.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
		output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
	} else if (codepoint <= 0xffff) {
		output.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
		output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
		output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
	} else {
		output.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
		output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
		output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
		output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
	}
}

// Input is valid UTF-8. Boundaries are Unicode scalars, not grapheme clusters.
std::size_t prefix_bytes(std::string_view text, std::size_t characters);
std::size_t text_length(std::string_view text);
void pop_back(std::string &text);
char32_t first_scalar(std::string_view text);
char32_t last_scalar(std::string_view text);
bool combining_mark(char32_t cp);
// Compose adjacent canonical pairs (e + acute, kana + dakuten), without
// changing stored text. Not a bidi/shaping engine or a full NFC normalizer.
std::string compose_pairs(std::string_view text);

} // namespace vangers::text

#endif
