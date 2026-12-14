#include "text.h"

#include "settings/text_encoding.h"
#include "text/utf8.h"

#include <cstring>
#include <stdexcept>

namespace vangers::iscreen {

std::vector<std::string> text_lines(std::string_view decoded) {
	std::vector<std::string> lines;
	std::size_t start = 0;
	for (std::size_t pos = 0; pos < decoded.size(); ++pos) {
		if (decoded[pos] != '\n' && decoded[pos] != '\r')
			continue;
		lines.emplace_back(decoded.substr(start, pos - start));
		if (decoded[pos] == '\r' && pos + 1 < decoded.size() && decoded[pos + 1] == '\n')
			++pos;
		start = pos + 1;
	}
	if (start < decoded.size())
		lines.emplace_back(decoded.substr(start));
	return lines;
}

void copy_text(char *destination, std::string_view value, std::size_t max_characters) {
	if (!settings::is_valid_utf8(value))
		throw std::invalid_argument("iscreen expects UTF-8 text");
	const auto count = text::prefix_bytes(value, max_characters);
	std::memmove(destination, value.data(), count);
	destination[count] = 0;
}

bool append_input(std::string &value, std::string_view input, std::size_t maximum, bool numeric) {
	if (!settings::is_valid_utf8(input))
		return false;
	const auto old_size = value.size();
	std::size_t count = text::text_length(value);
	while (!input.empty() && count < maximum) {
		const auto cp = text::first_scalar(input);
		const auto bytes = text::prefix_bytes(input, 1);
		if (cp >= 32 && cp != 127 && (!numeric || (cp >= '0' && cp <= '9'))) {
			value.append(input.substr(0, bytes));
			++count;
		}
		input.remove_prefix(bytes);
	}
	return value.size() != old_size;
}

} // namespace vangers::iscreen
