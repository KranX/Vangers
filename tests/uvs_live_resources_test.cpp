#include "uvs/live_commands.h"

#include <iostream>

namespace {

int failures = 0;

void Check(bool condition, const char *name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

} // namespace

int main() {
	using vangers::uvs::ClampResource;

	Check(ClampResource(0, 100) == 0, "zero");
	Check(ClampResource(50, 100) == 50, "inside range");
	Check(ClampResource(100, 100) == 100, "at maximum");
	Check(ClampResource(150, 100) == 100, "above maximum");
	Check(ClampResource(-1, 100) == 0, "negative value");
	Check(ClampResource(5, 0) == 0, "zero maximum");
	Check(ClampResource(5, -10) == 0, "negative maximum");

	return failures == 0 ? 0 : 1;
}
