#include "ui/embedded_source.h"

#include <fstream>
#include <sstream>

namespace vangers::ui {
namespace {

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

} // namespace

bool ReadEmbeddedTomlSource(const std::string &path, std::string *toml, std::string *error) {
	if (toml == nullptr) {
		return Fail(error, "embedded TOML output is null");
	}
	std::ifstream stream(path, std::ios::binary);
	if (!stream) {
		return Fail(error, "cannot open source: " + path);
	}
	std::ostringstream buffer;
	buffer << stream.rdbuf();
	const std::string source = buffer.str();

	const std::size_t return_pos = source.rfind("return");
	if (return_pos == std::string::npos) {
		return Fail(error, "source has no return statement: " + path);
	}
	const std::size_t open = source.find('[', return_pos);
	if (open == std::string::npos) {
		return Fail(error, "source has no long-string opener: " + path);
	}
	std::size_t equals = 0;
	while (open + 1 + equals < source.size() && source[open + 1 + equals] == '=') {
		++equals;
	}
	if (open + 1 + equals >= source.size() || source[open + 1 + equals] != '[') {
		return Fail(error, "source does not use a long string: " + path);
	}
	const std::string closer = "]" + std::string(equals, '=') + "]";
	const std::size_t start = open + 2 + equals;
	const std::size_t end = source.find(closer, start);
	if (end == std::string::npos) {
		return Fail(error, "source long string is not closed: " + path);
	}
	*toml = source.substr(start, end - start);
	return true;
}

} // namespace vangers::ui
