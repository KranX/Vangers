#ifndef VANGERS_ISCREEN_TEXT_H
#define VANGERS_ISCREEN_TEXT_H

#include <string>
#include <string_view>
#include <vector>

namespace vangers::iscreen {

// Split decoded UTF-8 without losing blank or unterminated lines.
std::vector<std::string> text_lines(std::string_view text);

// Fixed UI buffers reserve four bytes per Unicode scalar, plus NUL/cursor.
// Truncation is by complete scalars, never by bytes.
void copy_text(char *destination, std::string_view text, std::size_t max_characters);
bool append_input(std::string &value, std::string_view input, std::size_t maximum, bool numeric);

} // namespace vangers::iscreen

#endif
